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

#include "EditorWindowMaterialEditor.h"
#include "EditorWorld.h"

#include "EditorInput.h"
#include "EditorVar.h"
#include "EditorHelper.h"
#include "../toolhub/ToolhubTheme.h"

#include <algorithm>
#include <cmath>

//------------------------------------------------------------------------------------

static tString gsTextureTypeStrings[] = 
{
	"1D",
	"2D",
	"Rect",
	"Cube",
	"3D"
};

static tString gsWrapTypeStrings[] =
{
	"Repeat",
	"Clamp",
	"ClampToEdge",
	"ClampToBorder"
};

static tString gsAnimModeStrings[] =
{
	"None",
	"Loop",
	"Oscillate",
};

static tString gsBlendModeStrings[] = 
{
	"None",
	"Add",
	"Mul",
	"Mulx2",
	"Alpha",
	"PremulAlpha",

	""
};

//-------------------------------------------------------------------

cEditorClassMaterial::cEditorClassMaterial(cEditorWindowMaterialEditor* apWindow)
{
	mpWindow = apWindow;
}

//-------------------------------------------------------------------

bool cEditorClassMaterial::Create(void *apData)
{
	iMaterialType* pMat = (iMaterialType*)apData;
	bool bSuccessfullyCreated = true;

	cEngine* pEng = mpWindow->GetEditor()->GetEngine();
	cResources* pRes = pEng->GetResources();
	iXmlDocument* pTempDoc = pRes->GetLowLevel()->CreateXmlDocument();

	for(int i=0;i<pMat->GetUserVariableNum();++i)
	{
		cMaterialUserVariable* pMatVar = pMat->GetUserVariable(i);
		cXmlElement* pVarData = pTempDoc->CreateChildElement("Var");

		pVarData->SetAttributeString("Name", pMatVar->msName);
		pVarData->SetAttributeString("Type", pEng->GetEngineTypeString(pMatVar->mType));
		pVarData->SetAttributeString("DefaultValue", pMatVar->msValue);
		pVarData->SetAttributeString("Description", pMatVar->msDescription);

		if(pMatVar->mvEnumValues.empty()==false)
		{
            cXmlElement* pEnumValues = pVarData->CreateChildElement("EnumValues");
			for(int j=0;j<(int)pMatVar->mvEnumValues.size();++j)
			{
				cXmlElement* pValue = pEnumValues->CreateChildElement("Value");
				pValue->SetAttributeString("Name", pMatVar->mvEnumValues[j]);
			}
		}

		iEditorVar* pVar = CreateVariableFromElement(pVarData);
		if(pVar==NULL)
		{
			bSuccessfullyCreated = false;
			break;
		}

		mvVariables.push_back(pVar);
	}

	pRes->DestroyXmlDocument(pTempDoc);
    
	return bSuccessfullyCreated;
}
//-------------------------------------------------------------------

cEditorClassInstance* cEditorClassMaterial::CreateInstance()
{
	cEditorClassInstance* pInstance = hplNew(cEditorClassInstance,(this));
	DumpVarsOnInstance(mvVariables, pInstance);

	return pInstance;
}

//-------------------------------------------------------------------
//-------------------------------------------------------------------



//-------------------------------------------------------------------
//-------------------------------------------------------------------
//-------------------------------------------------------------------


//------------------------------------------------------------------------------------

cTextureWrapper::cTextureWrapper(cMaterialWrapper* apMat, eMaterialTexture aUnit)
{
	mpMat = apMat;
	mUnit = aUnit;

	mpTexture = NULL;

	mTimeStamp.hours=0;
	mTimeStamp.minutes=0;
	mTimeStamp.seconds=0;
	mTimeStamp.month_day=0;
	mTimeStamp.year=0;
	mTimeStamp.year_day=0;
	mTimeStamp.week_day=0;
	mTimeStamp.month=0;

	Reset();
}

//------------------------------------------------------------------------------------

cTextureWrapper::~cTextureWrapper()
{
	if(mpTexture)
		mpMat->mpMatEditor->GetEditor()->GetEngine()->GetGraphics()->DestroyTexture(mpTexture);
}

//------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------

void cTextureWrapper::Reset()
{
	mbValid = false;
	mbEnabled = false;
	mbNeedsReload = true;
	mbUpdated = true;

	mbMipMaps=true;
	mbCompressed=false;

	msFile=_W("");
	msWrap="Repeat";
	msAnimMode = "None";
	mfFrameTime = 0;
}

//------------------------------------------------------------------------------------

void cTextureWrapper::Load(cXmlElement* apElement)
{
    mbMipMaps = apElement->GetAttributeBool("MipMaps");
	mbCompressed = apElement->GetAttributeBool("Compress");
	msFile = cString::To16Char(apElement->GetAttributeString("File"));
	msWrap = apElement->GetAttributeString("Wrap", "Repeat");
	msAnimMode = apElement->GetAttributeString("AnimMode", "None");
	mfFrameTime = apElement->GetAttributeFloat("AnimFrameTime");
}

//------------------------------------------------------------------------------------

void cTextureWrapper::Save(cXmlElement* apElement)
{
	cMaterialManager* pManMgr = mpMat->mpMatEditor->GetEditor()->GetEngine()->GetResources()->GetMaterialManager();
	apElement->SetValue(pManMgr->GetTextureString(mUnit));

	apElement->SetAttributeBool("MipMaps", mbMipMaps);
	apElement->SetAttributeBool("Compress", mbCompressed);
	apElement->SetAttributeString("File", cString::To8Char(msFile));
	apElement->SetAttributeString("Type", msType);
	apElement->SetAttributeString("Wrap", msWrap);
	apElement->SetAttributeString("AnimMode", msAnimMode);
	apElement->SetAttributeFloat("AnimFrameTime", mfFrameTime);
}

//------------------------------------------------------------------------------------

void cTextureWrapper::Reload()
{
	if(mbNeedsReload)
	{
		mbValid = false;

		if(msFile==_W(""))
			return;

		cEngine* pEng = mpMat->mpMatEditor->GetEditor()->GetEngine();
		cGraphics* pGfx = pEng->GetGraphics();
		cResources* pRes = pEng->GetResources();
		cMaterialManager* pMatMgr = pRes->GetMaterialManager();
		cFileSearcher* pSearcher = pRes->GetFileSearcher();
		cBitmapLoaderHandler* pLoader = pRes->GetBitmapLoaderHandler();

		tWString sFullPath = pSearcher->GetFilePath(cString::To8Char(msFile));
		Log("Loading texture %s...", cString::To8Char(sFullPath).c_str());
		cBitmap* pBmp = pLoader->LoadBitmap(sFullPath, 0);
		if(pBmp==NULL)
		{
			Log("failed\n");
			return;
		}

		mTimeStamp = cPlatform::FileModifiedDate(sFullPath);
		eTextureType type = GetTextureTypeFromBitmap(pBmp);
		if(mpTexture==NULL || (mpTexture && type!=mpTexture->GetType()))
		{
			// Detach preview material before destroying texture so same-frame render cannot dereference freed GPU texture
			if(mpMat && mpMat->GetEditorWindow())
				mpMat->GetEditorWindow()->UpdatePreview(NULL);
			if(mpTexture) pGfx->DestroyTexture(mpTexture);
			mpTexture = pGfx->CreateTexture(pMatMgr->GetTextureString(mUnit), type, eTextureUsage_Normal);
		}
		if(mpTexture)
			mpTexture->SetUseMipMaps(mbMipMaps);

		mbValid = (mpTexture!=NULL && mpTexture->CreateFromBitmap(pBmp));
		if(mbValid)
		{
			Log("success\n");
			mbNeedsReload = false;
			msType = gsTextureTypeStrings[type];
			mpTexture->SetFullPath(sFullPath);
		}
		
		hplDelete(pBmp);
	}
}

//------------------------------------------------------------------------------------

void cTextureWrapper::Update()
{
	cEngine* pEng = mpMat->mpMatEditor->GetEditor()->GetEngine();
	cGraphics* pGfx = pEng->GetGraphics();
	cResources* pRes = pEng->GetResources();
	cMaterialManager* pMatMgr = pRes->GetMaterialManager();

	if(mbUpdated)
	{
		mpMat->mbPreviewUpdated = true;

		Reload();
		if(mbValid==false)
			return;
		
		eTextureWrap wrap = pMatMgr->GetWrap(msWrap);
		mpTexture->SetWrapR(wrap);
		mpTexture->SetWrapS(wrap);
		mpTexture->SetWrapT(wrap);

		mpTexture->SetAnimMode(pMatMgr->GetAnimMode(msAnimMode));
		mpTexture->SetFrameTime(mfFrameTime);

		mbUpdated = false;
	}
}

//------------------------------------------------------------------------------------

void cTextureWrapper::CreateFromTexture(iTexture* apTexture)
{
	Reset();
	SetNeedsReload();
	SetUpdated();

	if(apTexture==NULL)
		return;

	mbEnabled = true;

	mbCompressed = apTexture->IsCompressed();
	mbMipMaps = apTexture->UsesMipMaps();
	msFile = apTexture->GetFullPath();
	msWrap = gsWrapTypeStrings[apTexture->GetWrapR()];
	msAnimMode = gsAnimModeStrings[apTexture->GetAnimMode()];
	mfFrameTime = apTexture->GetFrameTime();
}

//------------------------------------------------------------------------------------

bool cTextureWrapper::CheckFileIsUpdated()
{
	if(msFile==_W(""))
		return false;

	tWString sFullPath = this->mpMat->mpMatEditor->GetEditor()->GetEngine()->GetResources()->GetFileSearcher()->GetFilePath(cString::To8Char(msFile));
	cDate newTimeStamp = cPlatform::FileModifiedDate(sFullPath);
	bool bUpdated = (mTimeStamp!=newTimeStamp);

	if(bUpdated)
	{
		SetNeedsReload();
		SetUpdated();
	}

	return bUpdated;
}

//------------------------------------------------------------------------------------

eTextureType cTextureWrapper::GetTextureTypeFromBitmap(cBitmap* apBmp)
{
	if(apBmp->GetNumOfImages()==6)
		return eTextureType_CubeMap;

	const cVector3l& vSize = apBmp->GetSize();
	if(vSize.z==1)
	{
		if(vSize.y==1)
			return eTextureType_1D;
		
		if(vSize.x%2!=0 || 
			vSize.y%2!=0)
			return eTextureType_Rect;

		return eTextureType_2D;
	}
	else
		return eTextureType_3D;
}

//------------------------------------------------------------------------------------

void cTextureWrapper::SetEnabled(bool abX)
{
	if(mbEnabled==abX)
		return;

	mbEnabled = abX;
	SetUpdated();
}

void cTextureWrapper::SetFile(const tWString& asX)
{
	if(msFile==asX)
		return;

	SetNeedsReload();
	SetUpdated();
	msFile = asX;

	mbEnabled = true;
}

//------------------------------------------------------------------------------------

void cTextureWrapper::SetWrap(const tWString& asX)
{
	tString sWrap = cString::To8Char(asX);
	if(msWrap==sWrap)
		return;

	SetUpdated();
	msWrap = sWrap;
}

//------------------------------------------------------------------------------------

void cTextureWrapper::SetAnimMode(const tWString& asX)
{
	tString sAnimMode = cString::To8Char(asX);
	if(msAnimMode==sAnimMode)
		return;

	SetUpdated();
	msAnimMode = sAnimMode;
}

//------------------------------------------------------------------------------------

void cTextureWrapper::SetCompressed(bool abX)
{
	if(mbCompressed==abX)
		return;

	SetNeedsReload();
	SetUpdated();
	mbCompressed = abX;
}

//------------------------------------------------------------------------------------

void cTextureWrapper::SetUseMipMaps(bool abX)
{
	if(mbMipMaps==abX)
		return;

	SetNeedsReload();
	SetUpdated();
	mbMipMaps = abX;
}

//------------------------------------------------------------------------------------

void cTextureWrapper::SetFrameTime(float afX)
{
	if(mfFrameTime==afX)
		return;

	SetUpdated();
	mfFrameTime = afX;
}
//------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------

cMaterialWrapper::cMaterialWrapper(cEditorWindowMaterialEditor* apEditor)
{
	mpMatEditor = apEditor;
	mpPreviewMat = NULL;

	cTextureManager* pTexMan = mpMatEditor->GetEditor()->GetEngine()->GetResources()->GetTextureManager();

	for(int i=0;i<eMaterialTexture_LastEnum;++i)
		mvTextures.push_back(hplNew(cTextureWrapper,(this, (eMaterialTexture)i)));

	mvDefaultTextures.resize(eMaterialTexture_LastEnum);
	mvDefaultTextures[eMaterialTexture_Diffuse] = pTexMan->Create2D("editor_default_diffuse.jpg", false);
	mvDefaultTextures[eMaterialTexture_NMap] = pTexMan->Create2D("editor_rect_nrm.jpg", false);
	for(int i=eMaterialTexture_NMap+1;i<eMaterialTexture_LastEnum;++i)
		mvDefaultTextures[i] = NULL;

	mpMatClass = NULL;
	mpClass = NULL;

	Reset();
}

//------------------------------------------------------------------------------------

cMaterialWrapper::~cMaterialWrapper()
{
	if(mpPreviewMat)
		mpMatEditor->GetEditor()->GetEngine()->GetResources()->GetMaterialManager()->Destroy(mpPreviewMat);

	if(mpClass)
	{
		hplDelete(mpClass);
		mpClass = NULL;
	}
	if(mpMatClass)
	{
		hplDelete(mpMatClass);
		mpMatClass = NULL;
	}

	for(int i=0;i<(int)mvTextures.size();++i)
	{
		hplDelete(mvTextures[i]);
	}
}

//------------------------------------------------------------------------------------

bool cMaterialWrapper::IsSaveable()
{
	bool bSaveable = false;
	for(int i=0;i<(int)mvTextures.size();++i)
	{
		cTextureWrapper* pTex = mvTextures[i];
		if(pTex->IsEnabled()==false || pTex->IsValid()==false)
			continue;

		bSaveable = true;
		break;
	}

	return bSaveable;
}

//------------------------------------------------------------------------------------

void cMaterialWrapper::Reset()
{
	mbPreviewUpdated = true;
	mbTypeChanged = true;

	msType = _W("");
	msPhysicsMat = _W("Default");
	mbDepthTest = true;
	mbUseAlpha = false;
	msBlendMode = _W("Add");

	for(int i=0;i<(int)mvTextures.size();++i)
		mvTextures[i]->Reset();

	mvUVAnimations.clear();



	GetPreviewMaterial();
}

//------------------------------------------------------------------------------------

void cMaterialWrapper::Load(const tWString& asFilename)
{
	cMaterialManager* pManager = mpMatEditor->GetEditor()->GetEngine()->GetResources()->GetMaterialManager();
	cMaterial* pMat = pManager->CreateMaterial(cString::To8Char(asFilename));

	if(pMat==NULL)
		return;
	
	SetType(cString::To16Char(pMat->GetType()->GetName()));
	SetDepthTest(pMat->GetDepthTest());
	SetUseAlpha(pMat->GetUseAlphaDissolveFilter());
	SetPhysicsMaterial(cString::To16Char(pMat->GetPhysicsMaterial()));

	tWString sBlendMode = cString::To16Char(gsBlendModeStrings[pMat->GetBlendMode()]);
	if(sBlendMode==_W("None"))
		SetBlendMode(_W("Add"));
	else
		SetBlendMode(sBlendMode);

	for(int i=0;i<eMaterialTexture_LastEnum;++i)
	{
		mvTextures[i]->CreateFromTexture(pMat->GetTexture((eMaterialTexture)i));
		mvTextures[i]->Update();
	}

	//////////////////////////////////////////////////
	// Load UV Animations
	ClearUVAnims();
	for(int i=0;i<pMat->GetUvAnimationNum();++i)
	{
		cMaterialUvAnimation* pAnim = pMat->GetUvAnimation(i);
		AddUVAnim(pAnim->mType, pAnim->mfSpeed, pAnim->mfAmp, pAnim->mAxis);
	}

	//////////////////////////////////////////////////
	// Load variables
	if(mpClass)
	{
		cResourceVarsObject* pVars = pMat->GetVarsObject();
		mpClass->LoadFromResourceVarsObject(pVars);
	}
	
	pManager->Destroy(pMat);
}

//------------------------------------------------------------------------------------

void cMaterialWrapper::Save(const tWString& asFilename)
{
	cResources* pRes = mpMatEditor->GetEditor()->GetEngine()->GetResources();
	cMaterialManager* pManager = pRes->GetMaterialManager();
	iXmlDocument* pDoc = pRes->GetLowLevel()->CreateXmlDocument();

	pDoc->SetValue("Material");
	cXmlElement* pMain = pDoc->CreateChildElement("Main");
	pMain->SetAttributeString("Type", cString::To8Char(msType));
	pMain->SetAttributeBool("DepthTest", mbDepthTest);
	pMain->SetAttributeBool("UseAlpha", mbUseAlpha);
	pMain->SetAttributeString("PhysicsMaterial", cString::To8Char(msPhysicsMat));
	pMain->SetAttributeString("BlendMode", cString::To8Char(msBlendMode));

	bool bSave = true;
	cXmlElement* pUnits = pDoc->CreateChildElement("TextureUnits");

	iMaterialType* pType = GetTypePointer();
	for(int i=0;i<pType->GetUsedTextureNum();++i)
	{
		cTextureWrapper* pTex = mvTextures[pType->GetUsedTexture(i)->mType];
		if(pTex->IsEnabled()==false || pTex->IsValid()==false)
			continue;

		cXmlElement* pUnit = pUnits->CreateChildElement();
		pTex->Save(pUnit);
	}

	/////////////////////////////////////////////////////
	// Save UV animations
	if(mvUVAnimations.empty()==false)
	{
		cXmlElement* pXmlAnims = pDoc->CreateChildElement("UvAnimations");
		tString sTypeStrings[] = 
		{
			"Translate",
			"Sin",
			"Rotate"
		};
		tString sAxisStrings[] = 
		{
			"X",
			"Y",
			"Z"
		};

		for(int i=0;i<(int)mvUVAnimations.size();++i)
		{
			cMaterialUvAnimation* pAnim = &(mvUVAnimations[i]);
			cXmlElement* pXmlAnim = pXmlAnims->CreateChildElement("Animation");
			pXmlAnim->SetAttributeString("Type", sTypeStrings[pAnim->mType]);
			pXmlAnim->SetAttributeString("Axis", sAxisStrings[pAnim->mAxis]);
			pXmlAnim->SetAttributeFloat("Speed", pAnim->mfSpeed);
			pXmlAnim->SetAttributeFloat("Amplitude", pAnim->mfAmp);
		}
	}

	///////////////////////////////////////////
	// Save user variables
	if(mpClass)
	{
		cXmlElement* pXmlUserVars = pDoc->CreateChildElement("SpecificVariables");

		mpClass->Save(pXmlUserVars);
	}

	if(bSave)
		pDoc->SaveToFile(asFilename);

	pRes->DestroyXmlDocument(pDoc);

	UpdateMaterialInMemory(cString::To8Char(asFilename));
}

//------------------------------------------------------------------------------------

void cMaterialWrapper::UpdateMaterialInMemory(const tString& asName)
{
	cResources* pRes = mpMatEditor->GetEditor()->GetEngine()->GetResources();
	cMaterialManager* pMatMgr = pRes->GetMaterialManager();
	cTextureManager* pTexMgr = pRes->GetTextureManager();

	cMaterial* pMat = pMatMgr->CreateMaterial(asName);
	if(pMat==NULL)
		return;
	pMat->DecUserCount();
	if(pMat->HasUsers()==false)
		return;

	pMat->SetType(GetTypePointer());
	pMat->SetPhysicsMaterial(cString::To8Char(msPhysicsMat));
	pMat->SetBlendMode(pMatMgr->GetBlendMode(cString::To8Char(msBlendMode)));
	pMat->SetDepthTest(mbDepthTest);

	for(int i=0;i<eMaterialTexture_LastEnum;++i)
	{
		iTexture* pOldTex = pMat->GetTexture((eMaterialTexture)i);
		pMat->SetTexture((eMaterialTexture)i, NULL);

		if(pOldTex)
			pTexMgr->Destroy(pOldTex);

        iTexture* pEditingTex = mvTextures[i]->GetTexture();
        if(pEditingTex)
		{
			tString sName = cString::GetFileName(cString::To8Char(pEditingTex->GetFullPath()));
			bool bMipMaps = pEditingTex->UsesMipMaps();
			eTextureWrap wrap = pEditingTex->GetWrapR();
			iTexture* pNewTex = NULL;
			switch(pEditingTex->GetType())
			{
			case eTextureType_1D:
				pNewTex = pTexMgr->Create1D(sName, bMipMaps); 
				break;
			case eTextureType_2D:
				pNewTex = pTexMgr->Create2D(sName, bMipMaps);
				break;
			case eTextureType_3D:
				pNewTex = pTexMgr->Create3D(sName, bMipMaps);
				break;
			case eTextureType_CubeMap:
				pNewTex = pTexMgr->CreateCubeMap(sName, bMipMaps);
				break;
			case eTextureType_Rect:
				pNewTex = pTexMgr->Create2D(sName, bMipMaps, eTextureType_Rect);
				break;
			}
			if(pNewTex)
			{
				pNewTex->SetWrapR(wrap);
				pNewTex->SetWrapS(wrap);
				pNewTex->SetWrapT(wrap);
				pMat->SetTexture((eMaterialTexture)i, pNewTex);
			}
		}
	}
	pMat->ClearUvAnimations();
	for(int i=0;i<(int)mvUVAnimations.size();++i)
	{
		cMaterialUvAnimation* pAnim = &(mvUVAnimations[i]);
		pMat->AddUvAnimation(pAnim->mType, pAnim->mfSpeed, pAnim->mfAmp, pAnim->mAxis);
	}
	pMat->Compile();
}

//------------------------------------------------------------------------------------

bool cMaterialWrapper::ReloadTextures()
{
	for(int i=0;i<(int)mvTextures.size();++i)
	{
		cTextureWrapper* pTex = mvTextures[i];
		if(pTex->CheckFileIsUpdated())
		{
			Log("Texture %s was update outside editor, updating...\n", cString::To8Char(pTex->GetFile()).c_str());
			pTex->Update();
			SetUpdated();

			return true;
		}
	}

	return false;
}

//------------------------------------------------------------------------------------

void cMaterialWrapper::SetType(const tWString& asType)
{
	if(msType==asType)
		return;

	mbPreviewUpdated = true;
	mbTypeChanged = true;
	msType = asType;

	/////////////////////////////////////////////
	// Type has changed, update user variables
	iMaterialType* pType = GetTypePointer();

	if(mpMatClass)
		hplDelete(mpMatClass);
	if(mpClass)
		hplDelete(mpClass);

	mpMatClass = hplNew(cEditorClassMaterial,(mpMatEditor));
	if(mpMatClass->Create(pType))
		mpClass = mpMatClass->CreateInstance();
	else
	{
		hplDelete(mpMatClass);
		mpMatClass = NULL;
		mpClass = NULL;
	}
}

//------------------------------------------------------------------------------------

void cMaterialWrapper::SetPhysicsMaterial(const tWString& asMat)
{
	if(msPhysicsMat==asMat)
		return;

	mbPreviewUpdated = true;
	msPhysicsMat = asMat;
}

//------------------------------------------------------------------------------------

void cMaterialWrapper::SetDepthTest(bool abX)
{
	if(mbDepthTest==abX)
		return;

	mbPreviewUpdated = true;
	mbDepthTest = abX;
}

//------------------------------------------------------------------------------------

void cMaterialWrapper::SetUseAlpha(bool abX)
{
	if(mbUseAlpha==abX)
		return;

	mbPreviewUpdated = true;
	mbUseAlpha = abX;
}

//------------------------------------------------------------------------------------

void cMaterialWrapper::SetBlendMode(const tWString& asMode)
{
	if(msBlendMode==asMode)
		return;

	mbPreviewUpdated = true;
	msBlendMode = asMode;
}

//------------------------------------------------------------------------------------

void cMaterialWrapper::AddUVAnim(eMaterialUvAnimation aType, float afSpeed, float afAmp, eMaterialAnimationAxis aAxis)
{
	mvUVAnimations.push_back(cMaterialUvAnimation(aType, afSpeed, afAmp, aAxis));

	mbPreviewUpdated = true;
}

//------------------------------------------------------------------------------------

void cMaterialWrapper::RemoveUVAnim(int alIdx)
{
	if(alIdx<0 || alIdx>=(int)mvUVAnimations.size())
		return;

	std::vector<cMaterialUvAnimation> vNewAnims;
	for(int i=0;i<(int)mvUVAnimations.size();++i)
	{
		if(i!=alIdx)
			vNewAnims.push_back(mvUVAnimations[i]);
	}
	mvUVAnimations = vNewAnims;
}

//------------------------------------------------------------------------------------

void cMaterialWrapper::ClearUVAnims()
{
	mvUVAnimations.clear();
}

//------------------------------------------------------------------------------------

cMaterialUvAnimation* cMaterialWrapper::GetUVAnim(int alIdx)
{
	if(alIdx<0 || alIdx>=(int)mvUVAnimations.size())
		return NULL;

	return &(mvUVAnimations[alIdx]);
}
//------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------


//------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------

cMaterial* cMaterialWrapper::GetPreviewMaterial()
{
	if(mbPreviewUpdated)
	{

		cEngine* pEng = mpMatEditor->GetEditor()->GetEngine();
		cGraphics* pGfx = pEng->GetGraphics();
		cMaterialManager* pManager = pEng->GetResources()->GetMaterialManager();

		//////////////////////////////////////////////
		// Destroy previous engine material
		if(mpPreviewMat)
		{
			pManager->Destroy(mpPreviewMat);
			mpPreviewMat=NULL;
		}

		iMaterialType* pType = GetTypePointer();
		if(pType==NULL)
			return NULL;

		if(mpPreviewMat==NULL)
		{
			mpPreviewMat = pManager->CreateCustomMaterial("PreviewMat", pType);
			mpPreviewMat->SetAutoDestroyTextures(false);
		}

			/*
		{
			mpPreviewMat = pManager->CreateCustomMaterial("PreviewMat", pType);
		}
		else
			mpPreviewMat->SetType(pType);
			*/

		mpPreviewMat->SetDepthTest(mbDepthTest);
		mpPreviewMat->SetBlendMode(pManager->GetBlendMode(cString::To8Char(msBlendMode)));

		for(int i=0;i<eMaterialTexture_LastEnum;++i)
		{
			iTexture* pTex = NULL;
			cTextureWrapper* pTexWrapper = mvTextures[i];
			if(pTexWrapper->IsEnabled() && pTexWrapper->IsValid())
				pTex = pTexWrapper->GetTexture();
			else
				pTex = mvDefaultTextures[i];
	
			mpPreviewMat->SetTexture((eMaterialTexture)i, pTex);
		}

		mpPreviewMat->ClearUvAnimations();
		for(int i=0;i<(int)mvUVAnimations.size();++i)
		{
			cMaterialUvAnimation* pAnim = &(mvUVAnimations[i]);
			mpPreviewMat->AddUvAnimation(pAnim->mType,pAnim->mfSpeed, pAnim->mfAmp, pAnim->mAxis);
		}

		if(mpClass)
		{
			cResourceVarsObject* pVarsObject = mpPreviewMat->GetVarsObject();
			for(int i=0;i<mpClass->GetVarInstanceNum();++i)
			{
				cEditorVarInstance* pVar = mpClass->GetVarInstance(i);

				pVarsObject->SetUserVariable(cString::To8Char(pVar->GetName()), cString::To8Char(pVar->GetValue()));
			}
			mpPreviewMat->LoadVariablesFromVarsObject(pVarsObject);
		}

		mpPreviewMat->Compile();

		mbPreviewUpdated=false;
	}

	return mpPreviewMat;
}

//------------------------------------------------------------------------------------

iMaterialType* cMaterialWrapper::GetTypePointer()
{
	cEngine* pEng = mpMatEditor->GetEditor()->GetEngine();
	cGraphics* pGfx = pEng->GetGraphics();

	return pGfx->GetMaterialType(cString::To8Char(msType));
}

//------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------

cTextureUnitPanel::cTextureUnitPanel(cEditorWindowMaterialEditor* apWin, eMaterialTexture aUnit)
{
	mpWindow = apWin;
	mUnit = aUnit;

	mpTextureWrapper = mpWindow->GetMaterial()->GetTextureWrapper(mUnit);

	cGraphics* pGfx = mpWindow->GetEditor()->GetEngine()->GetGraphics();
	iWidget* pParent = apWin->GetFrameUnits();
	tString sLabel = mpWindow->GetEditor()->GetEngine()->GetResources()->GetMaterialManager()->GetTextureString(mUnit);
	cGuiSet* pSet = mpWindow->GetSet();

	mpHandle = pSet->CreateWidgetDummy(0, pParent);
	mpLUnit = pSet->CreateWidgetLabel(0, -1, cString::To16Char(sLabel), mpHandle);
	mpLUnit->SetDefaultFontSize(cVector2f(12));
	mpLUnit->SetAutogenerateSize(true);

	mpInputs = pSet->CreateWidgetDummy(cVector3f(10, cMath::Max(16.0f, mpLUnit->GetSize().y + 4.0f), 0), mpHandle);

	bool bStandAlone = apWin->mbStandAlone;
	float fFileBoxW = bStandAlone ? 140.0f : 75.0f;
	float fEnumBoxW = bStandAlone ? 140.0f : 100.0f;
	float fNumBoxW = bStandAlone ? 80.0f : 50.0f;
	float fVGap = bStandAlone ? 4.0f : 0.0f;
	cVector3f vThumbPos = bStandAlone ? cVector3f(182, 16, -0.01f) : cVector3f(150, 15, -0.01f);
	cVector2f vThumbSize = bStandAlone ? cVector2f(120) : cVector2f(100);

	cVector3f vPos = 0;

	mpInpFile = mpWindow->CreateInputFile(vPos, _W("File"), "", mpInputs, fFileBoxW);
	mpInpFile->SetBrowserType(eEditorResourceType_Texture);
	if(cString::ToLowerCase(sLabel)=="cubemap")
		mpInpFile->SetBrowserSubType(eEditorTextureResourceType_CubeMap);
	mpInpFile->SetUserData(this);

	vPos.y += mpInpFile->GetSize().y + fVGap; 

	cWidgetFrame* pFThumb = pSet->CreateWidgetFrame(vThumbPos, vThumbSize, false, mpInputs);
	pFThumb->SetBackgroundZ(0);
	pFThumb->SetDrawBackground(true);
	pFThumb->SetBackGroundColor((pSet->GetSkin() && pSet->GetSkin()->IsModernDarkTheme())
								? pSet->GetSkin()->GetThemeColors().mInputWell
								: cColor(0, 1));
	
	mpImgThumb = pSet->CreateWidgetImage("", cVector3f(0,0,0.01f), vThumbSize, eGuiMaterial_Diffuse, false, pFThumb);

	mpInpWrap = mpWindow->CreateInputEnum(vPos, _W("Wrap Mode"), "", tWStringList(), mpInputs, fEnumBoxW);
	mpInpWrap->AddValue(_W("Repeat"));
	mpInpWrap->AddValue(_W("Clamp"));
	mpInpWrap->AddValue(_W("ClampToEdge"));
	mpInpWrap->AddValue(_W("ClampToBorder"));
	mpInpWrap->SetUserData(this);

	vPos.y += mpInpWrap->GetSize().y + fVGap;

	mpInpMipMaps = mpWindow->CreateInputBool(vPos, _W("Use Mip Maps"), "", mpInputs);
	mpInpMipMaps->SetUserData(this);

	vPos.y += mpInpMipMaps->GetSize().y + fVGap;

	mpInpAnimMode = mpWindow->CreateInputEnum(vPos, _W("Animation mode"), "", tWStringList(), mpInputs, fEnumBoxW);
	mpInpAnimMode->AddValue(_W("None"));
	mpInpAnimMode->AddValue(_W("Loop"));
	mpInpAnimMode->AddValue(_W("Oscillate"));
	mpInpAnimMode->SetUserData(this);

	vPos.y += mpInpAnimMode->GetSize().y + fVGap;

	mpInpFrameTime = mpWindow->CreateInputNumber(vPos, _W("Frame time"), "", mpInputs, fNumBoxW);
	mpInpFrameTime->SetUserData(this);

	Reset();
}

//------------------------------------------------------------------------------------

cTextureUnitPanel::~cTextureUnitPanel()
{
}

//------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------

void cTextureUnitPanel::Reset()
{
	cGuiGfxElement* pImg = mpImgThumb->GetImage();
	if(pImg)
		mpWindow->GetSet()->GetGui()->DestroyGfx(pImg);
	mpImgThumb->SetImage(NULL);

	Update();
}

//------------------------------------------------------------------------------------

void cTextureUnitPanel::Update()
{
	cGui* pGui = mpWindow->GetSet()->GetGui();
	cGuiGfxElement* pImg = mpImgThumb->GetImage();
	if(pImg)
		pGui->DestroyGfx(pImg);

	if(mpTextureWrapper->IsValid()==false)
	{
		mpInpFile->SetValue(_W(""), false);
		pImg = NULL;
	}
	else
	{
		const tWString& sTextureFile = mpTextureWrapper->GetFile();
		mpInpFile->SetValue(mpTextureWrapper->GetFile(), false);
		iTexture* pTex = mpTextureWrapper->GetTexture();
		if(pTex)
			pImg = pGui->CreateGfxTexture(pTex, false, eGuiMaterial_Alpha);
	}

	mpInpFile->SetInitialPath(mpWindow->msLastTexturePath);

	mpInpMipMaps->SetValue(mpTextureWrapper->GetUseMipMaps(), false);
	mpInpWrap->SetValue(mpWindow->GetEditor()->GetEngine()->GetResources()->GetMaterialManager()->GetWrap(mpTextureWrapper->GetWrap()), false);
		

	mpImgThumb->SetImage(pImg);
	((iEditorInput*)mpInpAnimMode)->SetValue(cString::To16Char(mpTextureWrapper->GetAnimMode()), false);
	mpInpFrameTime->SetValue(mpTextureWrapper->GetFrameTime(), false);

}

//------------------------------------------------------------------------------------

void cTextureUnitPanel::UpdateTexture()
{
	mpTextureWrapper->Update();
}

//------------------------------------------------------------------------------------

bool cTextureUnitPanel::PanelSpecificInputCallback(iEditorInput* apInput)
{
	cMaterialWrapper* pMat = mpWindow->GetMaterial();
	cGraphics* pGfx = mpWindow->GetEditor()->GetEngine()->GetGraphics();
	if(apInput==mpInpFile)
	{
		mpTextureWrapper->SetFile(mpInpFile->GetValue());
		mpWindow->msLastTexturePath = mpInpFile->GetValue();
		mpWindow->GetEditor()->SetLayoutNeedsUpdate(true);
	}
	else if(apInput==mpInpMipMaps)
	{
		mpTextureWrapper->SetUseMipMaps(mpInpMipMaps->GetValue());
	}
	else if(apInput==mpInpWrap)
	{
		mpTextureWrapper->SetWrap(mpInpWrap->GetEnumValue(mpInpWrap->GetValue()));
	}
	else if(apInput==mpInpAnimMode)
	{
		mpTextureWrapper->SetAnimMode(mpInpAnimMode->GetEnumValue(mpInpAnimMode->GetValue()));
	}
	else if(apInput==mpInpFrameTime)
	{
		mpTextureWrapper->SetFrameTime(mpInpFrameTime->GetValue());
	}

	mpTextureWrapper->Update();
	mpWindow->SetPreviewUpdated();
	Update();

	return true;
}

//------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------


cEditorWindowMaterialEditor::cEditorWindowMaterialEditor(iEditorBase* apEditor, iFrameBuffer* apFB, 
														 const tWString& asMatFile, cEditorInputFile* apInput, 
														 bool abStandAlone) : iEditorWindowPopUp(apEditor,"Material Editor Window", 
																								 abStandAlone==false, abStandAlone==false, abStandAlone==false,
																								 cVector2f(900,725)),
																			  iEditorViewport(apEditor, NULL, NULL, true)
{
	///////////////////////////////////////////////////////////////
	// Set up world
	tString sMatWorldName = mpEditor->IsToolhubManaged() ? (mpEditor->GetInstanceName() + "_Mat") : tString("Mat");
	mpMatWorld = mpEditor->GetEngine()->GetScene()->CreateWorld(sMatWorldName);
	mmtxRotation = cMatrixf::Identity;
	mpStandAloneMenu = NULL;
	mpLblActiveFile = NULL;
	mpContentScrollFrame = NULL;
	mpGPreview = NULL;
	mpGGeneral = NULL;
	mpGUVAnims = NULL;
	mpGTextureUnits = NULL;
	mpGMaterialVars = NULL;
	mpCmbMatTemplate = NULL;
	mpBApplyTemplate = NULL;
	mpInpOrbitLight = NULL;
	mpBAutoMatchMaps = NULL;
	mpBReloadTextures = NULL;
	mbOrbitLightEnabled = false;
	mfLightOrbitAngle = 0.0f;

	mpMatWorld->SetSkyBoxColor(cColor(0.118f, 0.133f, 0.165f, 1.0f));
	mpMatWorld->SetSkyBoxActive(true);

	// Load models
	cResources* pRes = mpEditor->GetEngine()->GetResources();
	cMeshManager* pManager = pRes->GetMeshManager();
	cMesh* pMesh = NULL;
	pMesh = pManager->CreateMesh("mateditor_cube.dae");
	if(pMesh)
		mvPreviewEntities.push_back(mpMatWorld->CreateMeshEntity("PrevBox", pMesh));

	pMesh = pManager->CreateMesh("mateditor_cylinder.dae");
	if(pMesh)
		mvPreviewEntities.push_back(mpMatWorld->CreateMeshEntity("PrevCylinder", pMesh));

	pMesh = pManager->CreateMesh("mateditor_sphere.dae");
	if(pMesh)
		mvPreviewEntities.push_back(mpMatWorld->CreateMeshEntity("PrevSphere", pMesh));

	pMesh = pManager->CreateMesh("mateditor_plane.dae");
	if(pMesh)
		mvPreviewEntities.push_back(mpMatWorld->CreateMeshEntity("PrevPlane", pMesh));

	for(int i=0;i<(int)mvPreviewEntities.size();++i)
	{
		mvPreviewEntities[i]->SetVisible(false);
		mvPreviewEntities[i]->SetActive(false);
	}
	mpCurrentPreviewEntity = NULL;

	mpFixedLight = mpMatWorld->CreateLightPoint();
	mpFixedLight->SetRadius(6);
	mpFixedLight->SetDiffuseColor(cColor(1,1));
	mpFixedLight->SetPosition(cVector3f(0,0,2.5f));

	mpMovableLight = mpMatWorld->CreateLightPoint();
	mpMovableLight->SetRadius(6);
	mpMovableLight->SetDiffuseColor(cColor(1,1));
	mpMovableLight->SetPosition(cVector3f(2.5f,0,0));

	mCamera.SetCameraType(eEditorCameraType_Orbit);
	mCamera.SetKeepOrientation(false);
	mCamera.SetTargetPosition(cVector3f(0));
	mCamera.SetCameraPosition(cVector3f(0,0,2.5f));
	mCamera.SetZoom(0,true);
	mCamera.UpdateCamera(0);

	mbMoveLight = false;
	mbMoveCamera = false;

	mbRotationEnabled = false;

	mpEngineViewport->SetWorld(mpMatWorld);
	mpEngineViewport->SetCamera(mCamera.GetEngineCamera());

	mpMaterial = NULL;

	mpInputPanel = NULL;

	mpDestInput = apInput;

	msInitMatFile = asMatFile;

	mbStandAlone = abStandAlone;
	mbMaterialDirty = false;
	mlMaterialRevision = 0;
}

//------------------------------------------------------------------------------------

cEditorWindowMaterialEditor::~cEditorWindowMaterialEditor()
{
	UpdatePreview(NULL);
	if(mpInputPanel)
	{
		hplDelete(mpInputPanel);
		mpInputPanel = NULL;
	}
	if(mpMaterial)
	{
		hplDelete(mpMaterial);
		mpMaterial = NULL;
	}
	STLDeleteAll(mvUnitPanels);

	iFrameBuffer* pFB = (mpEngineViewport && mpEngineViewport->GetRenderTarget()) ? mpEngineViewport->GetRenderTarget()->mpFrameBuffer : NULL;
	if(pFB)
	{
		cGraphics* pGfx = mpEditor->GetEngine()->GetGraphics();
		iTexture* pColorTex = (iTexture*)pFB->GetColorBuffer(0);
		SetFrameBuffer(NULL);
		pGfx->DestroyFrameBuffer(pFB);
		if(pColorTex)
			pGfx->DestroyTexture(pColorTex);
	}

	mpEditor->GetEngine()->GetScene()->DestroyWorld(mpMatWorld);
}

//------------------------------------------------------------------------------------

void cEditorWindowMaterialEditor::SetUpUnits()
{
	for(int i = 0; i< eMaterialTexture_LastEnum; ++i)
	{
		cEditorInputBool* pSwitch = mvUnitSwitches[i];
		cTextureUnitPanel* pPanel = mvUnitPanels[i];
		pSwitch->GetHandle()->SetEnabled(false);
		pSwitch->GetHandle()->SetVisible(false);		
		pPanel->GetHandle()->SetEnabled(false);
		pPanel->GetHandle()->SetVisible(false);
		pPanel->Update();
	}

	if(mpMaterial==NULL)
		return;
		
	iMaterialType* pType = mpMaterial->GetTypePointer();
	if(pType==NULL)
		return;

	cVector3f vSwitchPos = mbStandAlone ? cVector3f(10, 14, 0.1f) : cVector3f(10, 10, 0.1f);
	float fSwitchGap = mbStandAlone ? 7.0f : 5.0f;
	for(int i=0;i<pType->GetUsedTextureNum();++i)
	{
		eMaterialTexture index = pType->GetUsedTexture(i)->mType;
		bool bIsEnabled = mpMaterial->GetTextureWrapper((eMaterialTexture)index)->IsEnabled();
		
		cEditorInputBool* pSwitch = mvUnitSwitches[index];
		pSwitch->GetHandle()->SetEnabled(true);
		pSwitch->GetHandle()->SetVisible(true);
		pSwitch->SetValue(bIsEnabled, false);
		pSwitch->GetHandle()->SetPosition(vSwitchPos);

		vSwitchPos.y += pSwitch->GetHandle()->GetSize().y + fSwitchGap;
	}
}

//------------------------------------------------------------------------------------

void cEditorWindowMaterialEditor::SetUpPanels()
{
	cVector3f vPanelPos = mbStandAlone ? cVector3f(4, 4, 0.1f) : cVector3f(0, 0, 0.1f);
	float fPanelGap = mbStandAlone ? 14.0f : 10.0f;
	for(int i=0;i<eMaterialTexture_LastEnum;++i)
	{
		bool bIsTextureEnabled = mpMaterial->GetTextureWrapper((eMaterialTexture)i)->IsEnabled();
		bool bIsShown = bIsTextureEnabled && mvUnitSwitches[i]->GetHandle()->IsVisible();
	
		cTextureUnitPanel* pPanel = mvUnitPanels[i];
		pPanel->GetHandle()->SetEnabled(bIsShown);
		pPanel->GetHandle()->SetVisible(bIsShown);
		pPanel->UpdateTexture();
		pPanel->Update();
		if(bIsShown)
		{
			pPanel->GetHandle()->SetPosition(vPanelPos);
			vPanelPos.y += pPanel->GetHandle()->GetSize().y + fPanelGap;
		}
	}
}

//------------------------------------------------------------------------------------

void cEditorWindowMaterialEditor::SetUpVars()
{
	if(mpInputPanel)
	{
		hplDelete(mpInputPanel);
		mpInputPanel = NULL;
	}

	cEditorClassInstance* pInstance = mpMaterial->GetClass();
	if(pInstance == NULL)
		return;
	mpInputPanel = pInstance->CreateInputPanel(this, mpFMaterialVars, true);
	
	if(mpInputPanel)
		mpInputPanel->Update();
}

//------------------------------------------------------------------------------------

bool cEditorWindowMaterialEditor::LoadMaterial(const tWString& asFilename)
{
	if(cString::ToLowerCaseW(cString::GetFileExtW(asFilename))!=_W("mat"))
	{
		mpEditor->ShowMessageBox(_W("Error"), asFilename + _W(" is not a material file"), _W("OK"), _W(""), NULL,NULL);
		return false;
	}

	tWString sFilename = asFilename;
	tWString sMatDir = cString::GetFilePathW(sFilename);
	if(!sMatDir.empty())
		mpEditor->GetEngine()->GetResources()->AddResourceDir(sMatDir, false);

	Reset();
	msMatFilename = sFilename;
	msLastTexturePath = msMatFilename;
	mpMaterial->Load(msMatFilename);
	mbMaterialDirty = false;
	mlMaterialRevision = 0;
	mpEditor->SetLayoutNeedsUpdate(true);

	return true;
}

//------------------------------------------------------------------------------------

void cEditorWindowMaterialEditor::SaveMaterial(const tWString& asFile)
{
	mpMaterial->Save(asFile);
	msMatFilename = asFile;
	mbMaterialDirty = false;

	mpEditor->SetLayoutNeedsUpdate(true);
}

//------------------------------------------------------------------------------------

bool cEditorWindowMaterialEditor::SaveMaterialSnapshot(const tWString& asTargetPath)
{
	if(mpMaterial == NULL || mpMaterial->IsSaveable() == false || asTargetPath.empty())
		return false;
	tWString sTmp = asTargetPath + _W(".tmp");
	mpMaterial->Save(sTmp);
	if(!cPlatform::FileExists(sTmp))
		return false;
	bool bOk = iEditorBase::ReplaceFileAtomically(sTmp, asTargetPath);
	if(!bOk)
		cPlatform::RemoveFile(sTmp);
	return bOk;
}

//------------------------------------------------------------------------------------

void cEditorWindowMaterialEditor::Command_New()
{
	Reset();
}

//------------------------------------------------------------------------------------

void cEditorWindowMaterialEditor::Command_Open()
{
	cGuiPopUpFilePicker* pPicker = mpSet->CreatePopUpLoadFilePicker(mvTempLoadedFiles, false, cString::GetFilePathW(msMatFilename), false, this, kGuiCallback(FilePickerLoad));
	pPicker->AddCategory(_W("Materials"), _W("*.mat"));
}

//------------------------------------------------------------------------------------

void cEditorWindowMaterialEditor::Command_Save()
{
	if(mpMaterial->IsSaveable()==false)
		return;
	if(msMatFilename==_W(""))
		Command_SaveAs();
	else
		SaveMaterial(msMatFilename);
}

//------------------------------------------------------------------------------------

void cEditorWindowMaterialEditor::Command_SaveAs()
{
	if(mpMaterial->IsSaveable()==false)
		return;
	mpSet->CreatePopUpSaveFilePicker(msMatFilename, _W("Materials"), _W("*.mat"), cString::GetFilePathW(msMatFilename), false, this, kGuiCallback(FilePickerSave));
}

//------------------------------------------------------------------------------------

void cEditorWindowMaterialEditor::Reset()
{
	mpWindow->SetText(_W("Unnamed material - Material Editor"));

	msMatFilename = _W("");
	mpMaterial->Reset();

	mpInpDepthTest->SetValue(true);
	mpInpMatType->SetValue(0);
	mpInpPhysicsMat->SetValue(0);
	mpInpBlendMode->SetValue(0);

	for(int i=0;i<(int)mvUnitPanels.size();++i)
		mvUnitPanels[i]->Reset();

	SetUpPanels();

	///////////////////////////////////////////////////////
	// Reset preview pane
	const tWString sCubeMapPath = mpEditor->GetEngine()->GetResources()->GetFileSearcher()->GetFilePath("editor_cubemap_default.dds");
	mpInpBGCubeMap->SetValue(sCubeMapPath);
	mpInpPreviewModel->SetValue(0);
	mpInpRotateModel->SetValue(false);
	if(mpInpOrbitLight) mpInpOrbitLight->SetValue(false);
	mbOrbitLightEnabled = false;
	mfLightOrbitAngle = 0.0f;
	mpInpBGType->SetValue(0);
	mpInpBGColor->SetValue(cColor(0.118f, 0.133f, 0.165f, 1.0f));

	mpInpFixedLightColor->SetValue(cColor(1));
	mpInpMovableLightColor->SetValue(cColor(1));
	mpMovableLight->SetPosition(cVector3f(2.5f,0,0));

	mCamera.SetCameraPosition(cVector3f(0,0,2.5f));
	mCamera.SetZoom(0,true);
	mCamera.UpdateCamera(0);

	SetPreviewUpdated();
	mbMaterialDirty = false;
	mlMaterialRevision = 0;
	mpEditor->SetLayoutNeedsUpdate(true);
}

//------------------------------------------------------------------------------------

bool cEditorWindowMaterialEditor::FilePickerLoad(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal==1)
	{
		msMatFilename = mvTempLoadedFiles.front();
		mvTempLoadedFiles.clear();
		LoadMaterial(msMatFilename);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowMaterialEditor,FilePickerLoad);

//------------------------------------------------------------------------------------

bool cEditorWindowMaterialEditor::FilePickerSave(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal==1)
		SaveMaterial(msMatFilename);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowMaterialEditor,FilePickerSave);

//------------------------------------------------------------------------------------

bool cEditorWindowMaterialEditor::ButtonPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget==mpBAddAnim)
	{
		mpMaterial->AddUVAnim(eMaterialUvAnimation_Translate,0,0,eMaterialAnimationAxis_X);
		MarkMaterialModified();
	}
	else if(apWidget==mpBRemAnim)
	{
		mpMaterial->RemoveUVAnim(mpInpUVAnimation->GetValue());
		MarkMaterialModified();
	}
	else if(apWidget==mpBAutoMatchMaps)
	{
		AutoMatchTextureSet();
	}
	else if(apWidget==mpBReloadTextures)
	{
		if(mpMaterial)
		{
			for(int i = 0; i < eMaterialTexture_LastEnum; ++i)
			{
				cTextureWrapper* pTex = mpMaterial->GetTextureWrapper((eMaterialTexture)i);
				if(pTex && pTex->IsEnabled() && !pTex->GetFile().empty())
				{
					pTex->SetNeedsReload();
					pTex->SetUpdated();
				}
			}
			mpMaterial->SetUpdated();
			SetPreviewUpdated();
		}
	}
	else if(apWidget==mpBApplyTemplate)
	{
		if(mpCmbMatTemplate)
			ApplyMaterialTemplate(mpCmbMatTemplate->GetSelectedItem());
	}

	mpEditor->SetLayoutNeedsUpdate(true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowMaterialEditor,ButtonPressed);

//------------------------------------------------------------------------------------

void cEditorWindowMaterialEditor::AutoMatchTextureSet()
{
	if(mpMaterial == NULL) return;
	cTextureWrapper* pDiff = mpMaterial->GetTextureWrapper(eMaterialTexture_Diffuse);
	if(pDiff == NULL || pDiff->GetFile().empty()) return;

	tWString sDiffFile = pDiff->GetFile();
	cResources* pRes = mpEditor->GetEngine()->GetResources();
	tWString sFullDiff = cPlatform::FileExists(sDiffFile)
						 ? sDiffFile
						 : pRes->GetFileSearcher()->GetFilePath(cString::To8Char(sDiffFile));
	if(sFullDiff.empty()) sFullDiff = sDiffFile;

	tWString sDir = cString::GetFilePathW(sFullDiff);
	if(sDir.empty()) return;
	pRes->AddResourceDir(sDir, false);
	tWString sSlashDir = cString::AddSlashAtEndW(sDir);

	// Scan folder once for case-insensitive matching across Linux and Windows
	tWStringList lstDirFiles;
	cPlatform::FindFilesInDir(lstDirFiles, sSlashDir, _W("*"), false);
	std::map<tString, tWString> mapLowToReal;
	for(tWStringListIt it = lstDirFiles.begin(); it != lstDirFiles.end(); ++it)
		mapLowToReal[cString::ToLowerCase(cString::To8Char(*it))] = *it;

	tString sBaseName = cString::SetFileExt(cString::To8Char(cString::GetFileNameW(sFullDiff)), "");
	tString sLowBase = cString::ToLowerCase(sBaseName);

	static const char* kDiffSuffixes[] = { "_diffuse", "_diff", "_albedo", "_color", "_col", "_d" };
	for(int i = 0; i < 6; ++i)
	{
		tString sSuf(kDiffSuffixes[i]);
		if(sLowBase.size() > sSuf.size() && sLowBase.compare(sLowBase.size() - sSuf.size(), sSuf.size(), sSuf) == 0)
		{
			sLowBase = sLowBase.substr(0, sLowBase.size() - sSuf.size());
			break;
		}
	}

	static const char* kExts[] = { ".dds", ".tga", ".png", ".jpg", ".bmp" };
	auto TryAssignUnit = [&](eMaterialTexture aUnit, const char* const* appSuffixes, int alCount)
	{
		cTextureWrapper* pUnit = mpMaterial->GetTextureWrapper(aUnit);
		if(pUnit == NULL) return;
		for(int s = 0; s < alCount; ++s)
		{
			for(int e = 0; e < 5; ++e)
			{
				tString sWantLow = sLowBase + appSuffixes[s] + kExts[e];
				std::map<tString, tWString>::const_iterator found = mapLowToReal.find(sWantLow);
				if(found != mapLowToReal.end())
				{
					tWString sCandFull = sSlashDir + found->second;
					tWString sRelPath = mpEditor ? mpEditor->GetPathRelToWD(sCandFull) : sCandFull;
					if(sRelPath.empty()) sRelPath = sCandFull;
					pUnit->SetEnabled(true);
					pUnit->SetFile(sRelPath);
					if(aUnit >= 0 && aUnit < (int)mvUnitPanels.size() && mvUnitPanels[aUnit])
						mvUnitPanels[aUnit]->Update();
					return;
				}
			}
		}
	};

	static const char* kNrmSuf[]    = { "_nrm", "_normal", "_norm", "_bump", "_n" };
	static const char* kSpecSuf[]   = { "_spec", "_specular", "_roughness", "_s" };
	static const char* kIllumSuf[]  = { "_illum", "_emissive", "_glow", "_i", "_e" };
	static const char* kHeightSuf[] = { "_height", "_disp", "_h" };
	static const char* kAlphaSuf[]  = { "_alpha", "_opacity", "_a" };

	TryAssignUnit(eMaterialTexture_NMap,         kNrmSuf,    5);
	TryAssignUnit(eMaterialTexture_Specular,     kSpecSuf,   4);
	TryAssignUnit(eMaterialTexture_Illumination, kIllumSuf,  5);
	TryAssignUnit(eMaterialTexture_Height,       kHeightSuf, 3);
	TryAssignUnit(eMaterialTexture_Alpha,        kAlphaSuf,  3);

	mpMaterial->SetUpdated();
	MarkMaterialModified();
	SetUpUnits();
	SetUpPanels();
	SetPreviewUpdated();
}

//------------------------------------------------------------------------------------

void cEditorWindowMaterialEditor::ApplyMaterialTemplate(int alTemplateIdx)
{
	if(mpMaterial == NULL) return;

	auto SetUnits = [&](bool bDiff, bool bNrm, bool bSpec, bool bIllum, bool bAlpha)
	{
		for(int u = 0; u < eMaterialTexture_LastEnum; ++u)
		{
			if(cTextureWrapper* pTW = mpMaterial->GetTextureWrapper((eMaterialTexture)u))
				pTW->SetEnabled(false);
		}
		if(cTextureWrapper* p = mpMaterial->GetTextureWrapper(eMaterialTexture_Diffuse))      p->SetEnabled(bDiff);
		if(cTextureWrapper* p = mpMaterial->GetTextureWrapper(eMaterialTexture_NMap))         p->SetEnabled(bNrm);
		if(cTextureWrapper* p = mpMaterial->GetTextureWrapper(eMaterialTexture_Specular))     p->SetEnabled(bSpec);
		if(cTextureWrapper* p = mpMaterial->GetTextureWrapper(eMaterialTexture_Illumination)) p->SetEnabled(bIllum);
		if(cTextureWrapper* p = mpMaterial->GetTextureWrapper(eMaterialTexture_Alpha))        p->SetEnabled(bAlpha);
	};

	switch(alTemplateIdx)
	{
	case 0: // Solid Prop / Wall
		mpMaterial->SetType(_W("soliddiffuse"));
		mpMaterial->SetDepthTest(true);
		mpMaterial->SetBlendMode(_W("Add"));
		SetUnits(true, true, true, false, false);
		break;
	case 1: // Emissive / Glowing
		mpMaterial->SetType(_W("soliddiffuse"));
		mpMaterial->SetDepthTest(true);
		mpMaterial->SetBlendMode(_W("Add"));
		SetUnits(true, true, true, true, false);
		break;
	case 2: // Glass / Translucent
		mpMaterial->SetType(_W("translucent"));
		mpMaterial->SetDepthTest(true);
		mpMaterial->SetBlendMode(_W("Alpha"));
		SetUnits(true, true, false, false, false);
		break;
	case 3: // Decal Overlay (cMaterialType_Decal uses Diffuse only)
		mpMaterial->SetType(_W("decal"));
		mpMaterial->SetDepthTest(true);
		mpMaterial->SetBlendMode(_W("Alpha"));
		SetUnits(true, false, false, false, false);
		break;
	case 4: // Particle (Additive Glow)
		mpMaterial->SetType(_W("translucent"));
		mpMaterial->SetDepthTest(true);
		mpMaterial->SetBlendMode(_W("Add"));
		SetUnits(true, false, false, false, false);
		break;
	case 5: // Particle (Alpha Smoke/Dust)
		mpMaterial->SetType(_W("translucent"));
		mpMaterial->SetDepthTest(true);
		mpMaterial->SetBlendMode(_W("Alpha"));
		SetUnits(true, false, false, false, false);
		break;
	}

	mpMaterial->SetUpdated();
	MarkMaterialModified();
	SetUpUnits();
	SetUpPanels();
	SetUpVars();
	SetPreviewUpdated();
}

//------------------------------------------------------------------------------------

void cEditorWindowMaterialEditor::UpdateUVAnimInputs()
{
	int lSelectedAnim = mpInpUVAnimation->GetValue();
	cMaterialUvAnimation* pAnim = mpMaterial->GetUVAnim(lSelectedAnim);
	if(pAnim)
	{
		mpInpUVAnimType->SetValue(pAnim->mType,false);
		mpInpUVAnimAxis->SetValue(pAnim->mAxis,false);
		mpInpUVAnimSpeed->SetValue(pAnim->mfSpeed,false);
		mpInpUVAnimAmp->SetValue(pAnim->mfAmp,false);
	}
	else
	{
		mpInpUVAnimType->SetValue(-1,false);
		mpInpUVAnimAxis->SetValue(-1,false);
		mpInpUVAnimSpeed->SetValue(0,false);
		mpInpUVAnimAmp->SetValue(0,false);
	}

	mpInpUVAnimType->GetHandle()->SetEnabled(pAnim!=NULL);
	mpInpUVAnimAxis->GetHandle()->SetEnabled(pAnim!=NULL);
	mpInpUVAnimSpeed->GetHandle()->SetEnabled(pAnim!=NULL);
	mpInpUVAnimAmp->GetHandle()->SetEnabled(pAnim!=NULL);
}

//------------------------------------------------------------------------------------

void cEditorWindowMaterialEditor::SetWindowCaption(const tWString& asCaption)
{
	if(mbStandAlone)
		mpEditor->SetWindowCaptionSafe(cString::To8Char(asCaption));
	else
		mpWindow->SetText(asCaption);
	UpdateActiveFileLabel();
}

//------------------------------------------------------------------------------------

void cEditorWindowMaterialEditor::UpdateActiveFileLabel()
{
	if(mpLblActiveFile == NULL)
		return;

	tWString sText;
	if(msMatFilename.empty())
	{
		sText = _W("Untitled.mat");
	}
	else
	{
		sText = mpEditor->GetPathRelToWD(msMatFilename);
		for(size_t i = 0; i < sText.size(); ++i)
		{
			if(sText[i] == L'\\')
				sText[i] = L'/';
		}
		if(sText.size() > 64)
			sText = _W("...") + sText.substr(sText.size() - 61);
	}
	mpLblActiveFile->SetText(sText);
}

//------------------------------------------------------------------------------------

void cEditorWindowMaterialEditor::CreateMaterial(const tString& asMat)
{
	SetPreviewUpdated();
}

//------------------------------------------------------------------------------------

void cEditorWindowMaterialEditor::UpdatePreview(cMaterial* apMat)
{
	for(int i=0;i<(int)this->mvPreviewEntities.size();++i)
	{
		cMesh* pMesh = mvPreviewEntities[i]->GetMesh();
		for(int j=0;j<pMesh->GetSubMeshNum();++j)
		{
			cSubMesh* pSubMesh = pMesh->GetSubMesh(j);
			pSubMesh->SetMaterial(apMat);
			if(apMat)apMat->IncUserCount();
		}
	}
}

//------------------------------------------------------------------------------------

void cEditorWindowMaterialEditor::OnInit()
{
	mpMaterial = hplNew(cMaterialWrapper,(this));
}

//------------------------------------------------------------------------------------

void cEditorWindowMaterialEditor::OnInitLayout()
{
	iEditorWindowPopUp::OnInitLayout();
	iWidget* pParent = (iWidget*)mpWindow;

	if(mbStandAlone)
	{
		float fTop = mpEditor->GetTopOffset();
		pParent = (iWidget*)mpBGFrame;
		mpWindow->SetSize(0);
		mpWindow->SetVisible(false);
		mpWindow->SetEnabled(false);
		mpBGFrame->SetPosition(cVector3f(0, fTop, 0.05f));
		mpBGFrame->SetSize(cVector2f(mpSet->GetVirtualSize().x, mpSet->GetVirtualSize().y - fTop));
		mpBGFrame->SetVisible(true);
		mpBGFrame->SetEnabled(true);
	}

	//////////////////////////////////////////////////
	// Window Main menu setup
	cWidgetMainMenu* pMenu = mpSet->CreateWidgetMainMenu(pParent);
	mpStandAloneMenu = pMenu;
	cWidgetMenuItem* pItem = pMenu->AddMenuItem(_W("File"));
	//////////////////
	// File.New
	mpMenuNew = pItem->AddMenuItem(_W("New"));
	mpMenuNew->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(MenuCallback));
	if(mbStandAlone) mpMenuNew->AddShortcut(eKeyModifier_Ctrl, eKey_N);
	pItem->AddSeparator();
	//////////////////
	// File.Open
	mpMenuOpen = pItem->AddMenuItem(_W("Open"));
	mpMenuOpen->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(MenuCallback));
	if(mbStandAlone) mpMenuOpen->AddShortcut(eKeyModifier_Ctrl, eKey_O);
	//////////////////
	// File.Save
	mpMenuSave = pItem->AddMenuItem(_W("Save"));
	mpMenuSave->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(MenuCallback));
	if(mbStandAlone) mpMenuSave->AddShortcut(eKeyModifier_Ctrl, eKey_S);
	//////////////////
	// File.Save As
	mpMenuSaveAs = pItem->AddMenuItem(_W("Save As"));
	mpMenuSaveAs->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(MenuCallback));
	pItem->AddSeparator();
	//////////////////
	// File.Exit
	mpMenuExit = pItem->AddMenuItem(_W("Exit"));
	mpMenuExit->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(MenuCallback));

	if(mbStandAlone)
	{
		float fMenuH = pMenu->GetSize().y;
		float fMenuW = pMenu->GetSize().x;
		float fLblW = cMath::Clamp(fMenuW - 140.0f, 160.0f, 460.0f);
		mpLblActiveFile = mpSet->CreateWidgetLabel(
			cVector3f(fMenuW - fLblW - 14.0f, (fMenuH - 16.0f) * 0.5f, 0.5f),
			cVector2f(fLblW, 16.0f), _W("Untitled.mat"), pMenu);
		mpLblActiveFile->SetTextAlign(eFontAlign_Right);
		mpLblActiveFile->SetClipActive(true);
		if(mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme())
			mpLblActiveFile->SetDefaultFontColor(mpSet->GetSkin()->GetThemeColors().mTextPrimary);
		UpdateActiveFileLabel();
	}


	float fStartY = pMenu->GetLocalPosition().y + pMenu->GetSize().y + 5;
	if(mbStandAlone)
	{
		float fMenuBottom = pMenu->GetLocalPosition().y + pMenu->GetSize().y + 2.0f;
		mpContentScrollFrame = mpSet->CreateWidgetFrame(
			cVector3f(0, fMenuBottom, 0.05f),
			cVector2f(mpBGFrame->GetSize().x, cMath::Max(100.0f, mpBGFrame->GetSize().y - fMenuBottom)),
			false, mpBGFrame, true, true);
		mpContentScrollFrame->SetDrawBackground(false);
		pParent = (iWidget*)mpContentScrollFrame;
		fStartY = 6.0f;
	}

	cWidgetGroup* pGroup = NULL;

	////////////////////////////////////////////////
	// Preview
	{
		pGroup = mpSet->CreateWidgetGroup(cVector3f(440,fStartY,0.1f), cVector2f(450,565), _W("Preview"), pParent);
		pGroup->SetAccentColor(cColor(0.18f, 0.82f, 0.92f, 1.0f));
		mpGPreview = pGroup;

		////////////////////////////////////////////////
		// Set up preview viewport
		CreateGuiViewport(pGroup);
		SetGuiViewportPos(cVector3f(10,10,0.1f));
		SetGuiViewportSize(cVector2f(430));

		cVector2l vPhysScreen = mpEditor->GetEngine()->GetGraphics()->GetLowLevel()->GetScreenSizeInt();
		int lRTW = mbStandAlone ? cMath::Clamp(1024, 512, cMath::Max(512, vPhysScreen.x)) : 512;
		int lRTH = mbStandAlone ? cMath::Clamp(1024, 512, cMath::Max(512, vPhysScreen.y)) : 512;

		iTexture* pTex = mpEditor->GetEngine()->GetGraphics()->CreateTexture("", eTextureType_Rect, eTextureUsage_RenderTarget);
		pTex->SetWrapR(eTextureWrap_ClampToEdge);
		pTex->SetWrapS(eTextureWrap_ClampToEdge);
		pTex->CreateFromRawData(cVector3l(lRTW, lRTH, 0), ePixelFormat_RGB, 0);

		tString sMatFBName = mpEditor->IsToolhubManaged() ? (mpEditor->GetInstanceName() + "_MaterialEditor") : tString("MaterialEditor");
		iFrameBuffer* pFB = mpEditor->GetEngine()->GetGraphics()->CreateFrameBuffer(sMatFBName);
		pFB->SetTexture2D(0, pTex);
		pFB->CompileAndValidate();
		SetFrameBuffer(pFB);

		SetEngineViewportPositionAndSize(0, cVector2l(lRTW, lRTH));
		UpdateViewport();
		SetViewportActive(true);

		////////////////////////////////
		// Preview Controls

		// Preview Model selector
		mpInpPreviewModel = CreateInputEnum(cVector3f(10,15,0.1f) + cVector3f(0,GetGuiViewportSize().y,0), _W("Model"), "", tWStringList(),pGroup, mbStandAlone ? 110.0f : 100.0f);
		mpInpPreviewModel->AddValue(_W("Box"));
		mpInpPreviewModel->AddValue(_W("Cylinder"));
		mpInpPreviewModel->AddValue(_W("Sphere"));
		mpInpPreviewModel->AddValue(_W("Plane"));

		// Rotate Model & Orbit Light
		mpInpRotateModel = CreateInputBool(mpInpPreviewModel->GetPosition() + cVector3f(mpInpPreviewModel->GetSize().x+10, 15, 0), _W("Rotate Model"), "", pGroup);
		mpInpOrbitLight = CreateInputBool(mpInpRotateModel->GetPosition() + cVector3f(mpInpRotateModel->GetSize().x + 12, 0, 0), _W("Orbit Light"), "", pGroup);

		// Background Type
		mpInpBGType = CreateInputEnum(mpInpPreviewModel->GetPosition()+ cVector3f(0,mpInpPreviewModel->GetSize().y + 10,0), _W("Background Type"), "", tWStringList(), pGroup, mbStandAlone ? 110.0f : 100.0f);
		mpInpBGType->AddValue(_W("CubeMap"));
		mpInpBGType->AddValue(_W("Flat"));

		// Background CubeMap
		mpInpBGCubeMap = CreateInputFile(mpInpBGType->GetPosition() + cVector3f(mpInpBGType->GetSize().x + 10,0,0), _W("CubeMap file"), "", pGroup, mbStandAlone ? 140.0f : 75.0f);
		mpInpBGCubeMap->SetBrowserSubType(eEditorTextureResourceType_CubeMap);
		// Background Color
		mpInpBGColor = CreateInputColorFrame(mpInpBGCubeMap->GetPosition() + cVector3f(mpInpBGCubeMap->GetSize().x +10,15,0), _W("Background color"),"", pGroup);

		// Lights color
		mpInpFixedLightColor = CreateInputColorFrame(mpInpBGType->GetPosition() + cVector3f(0,mpInpBGType->GetSize().y+10,0),_W("Fixed light color"),"", pGroup);
		mpInpMovableLightColor = CreateInputColorFrame(mpInpFixedLightColor->GetPosition() + cVector3f(mpInpFixedLightColor->GetSize().x+10,0,0),_W("Movable light color"),"", pGroup);
	}



	cVector3f vPos;
	////////////////////////////////////////////////////////
	// General inputs
	{
		pGroup = mpSet->CreateWidgetGroup(cVector3f(10,fStartY,0.1f), cVector2f(420, mbStandAlone ? 114.0f : 85.0f), _W("General"), pParent);
		pGroup->SetAccentColor(cColor(0.36f, 0.68f, 0.98f, 1.0f));
		mpGGeneral = pGroup;

		if(mbStandAlone)
		{
			vPos = cVector3f(12, 14, 0.1f);
			mpInpMatType = CreateInputEnum(vPos, _W("Type:"), "", tWStringList(), pGroup, 140);
			tStringVec vTypeNames = mpEditor->GetEngine()->GetGraphics()->GetMaterialTypeNames();
			for(int i=0;i<(int)vTypeNames.size();++i)
				mpInpMatType->AddValue(cString::To16Char(vTypeNames[i]));

			vPos.y += mpInpMatType->GetSize().y + 6;
			mpInpPhysicsMat = CreateInputEnum(vPos, _W("Physics Material"), "", tWStringList(), pGroup, 140);
			cSurfaceDataIterator it = mpEditor->GetEngine()->GetPhysics()->GetSurfaceDataIterator();
			while(it.HasNext())
			{
				cSurfaceData* pData = it.Next();
				mpInpPhysicsMat->AddValue(cString::To16Char(pData->GetName()));
			}

			vPos = cVector3f(172, 14, 0.1f);
			mpInpBlendMode = CreateInputEnum(vPos, _W("Blend Mode"), "", tWStringList(), pGroup, 140);
			for(int i=1;gsBlendModeStrings[i]!="";++i)
				mpInpBlendMode->AddValue(cString::To16Char(gsBlendModeStrings[i]));

			vPos.y += mpInpBlendMode->GetSize().y + 6;
			mpInpValue = CreateInputNumber(vPos, _W("Value"), "", pGroup, 80);

			mpInpDepthTest = CreateInputBool(cVector3f(334, 18, 0.1f), _W("Depth Test"), "", pGroup);

			// Quick Material Templates right inside General
			mpCmbMatTemplate = mpSet->CreateWidgetComboBox(cVector3f(334, 48, 0.1f), cVector2f(148, 22), _W(""), pGroup);
			mpCmbMatTemplate->AddItem(_W("Solid Prop / Wall"));
			mpCmbMatTemplate->AddItem(_W("Emissive / Glowing"));
			mpCmbMatTemplate->AddItem(_W("Glass / Translucent"));
			mpCmbMatTemplate->AddItem(_W("Decal Overlay"));
			mpCmbMatTemplate->AddItem(_W("Particle (Additive)"));
			mpCmbMatTemplate->AddItem(_W("Particle (Alpha)"));
			mpCmbMatTemplate->SetSelectedItem(0, false, false);

			mpBApplyTemplate = mpSet->CreateWidgetButton(cVector3f(334, 75, 0.1f), cVector2f(148, 24), _W("Apply Template"), pGroup);
			if(cGuiGfxElement* pWand = cToolhubTheme::LoadHiDpiIcon(mpEditor->GetEngine(), "ui_wand", cVector2f(13, 13)))
				mpBApplyTemplate->SetImage(pWand, false);
			mpBApplyTemplate->SetToolTip(_W("Configure material type, blend mode & texture units from a preset"));
			mpBApplyTemplate->SetToolTipEnabled(true);
			mpBApplyTemplate->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ButtonPressed));
		}
		else
		{
			vPos = cVector3f(10,10,0.1f);
			// Material Type
			mpInpMatType = CreateInputEnum(vPos, _W("Type:"), "", tWStringList(), pGroup);
			
			// Add type names
			tStringVec vTypeNames = mpEditor->GetEngine()->GetGraphics()->GetMaterialTypeNames();
			for(int i=0;i<(int)vTypeNames.size();++i)
				mpInpMatType->AddValue(cString::To16Char(vTypeNames[i]));

			vPos.y += mpInpMatType->GetSize().y;

			// Physisc material
			mpInpPhysicsMat = CreateInputEnum(vPos, _W("Physics Material"), "", tWStringList(), pGroup);
			// Populate physics material data
			cSurfaceDataIterator it = mpEditor->GetEngine()->GetPhysics()->GetSurfaceDataIterator();
			while(it.HasNext())
			{
				cSurfaceData* pData = it.Next();
				mpInpPhysicsMat->AddValue(cString::To16Char(pData->GetName()));
			}

			vPos = cVector3f(130, 22, 0.1f);
			// Depth Test
			mpInpDepthTest = CreateInputBool(vPos, _W("Depth Test"), "", pGroup);

			vPos.y += mpInpDepthTest->GetSize().y;

			// Value (TODO: I still dont know what this is for)
			mpInpValue = CreateInputNumber(vPos, _W("Value"), "", pGroup);

			vPos = cVector3f(230,10, 0.1f);

			// Blend Mode
			mpInpBlendMode = CreateInputEnum(vPos, _W("Blend Mode"), "", tWStringList(), pGroup);
			// Add blend modes
			for(int i=1;gsBlendModeStrings[i]!="";++i)
				mpInpBlendMode->AddValue(cString::To16Char(gsBlendModeStrings[i]));
		}
	}

	vPos = cVector3f(10, mpInpPhysicsMat->GetPosition().y + mpInpPhysicsMat->GetSize().y+10,0.1f);

	////////////////////////////////////////
	// Animations
	{
		pGroup = mpSet->CreateWidgetGroup(pGroup->GetLocalPosition() + cVector3f(0, pGroup->GetSize().y+10,0), cVector2f(420, mbStandAlone ? 98.0f : 80.0f), _W("UV Animations"), pParent);
		pGroup->SetAccentColor(cColor(0.68f, 0.50f, 0.98f, 1.0f));
		mpGUVAnims = pGroup;

		if(mbStandAlone)
		{
			vPos = cVector3f(12, 14, 0.1f);

			mpInpUVAnimation = CreateInputEnum(vPos, _W("UV Animation"), "", tWStringList(), pGroup, 118);

			mpBAddAnim = mpSet->CreateWidgetButton(vPos + cVector3f(0, mpInpUVAnimation->GetSize().y + 6, 0), cVector2f(56, 22), _W("Create"), pGroup);
			mpBAddAnim->AddCallback(eGuiMessage_ButtonPressed,this,kGuiCallback(ButtonPressed));

			mpBRemAnim = mpSet->CreateWidgetButton(vPos + cVector3f(62, mpInpUVAnimation->GetSize().y + 6, 0), cVector2f(56, 22), _W("Delete"), pGroup);
			mpBRemAnim->AddCallback(eGuiMessage_ButtonPressed,this,kGuiCallback(ButtonPressed));

			mpInpUVAnimType = CreateInputEnum(cVector3f(146, 14, 0.1f), _W("Anim Type"), "", tWStringList(), pGroup, 92);
			mpInpUVAnimType->AddValue(_W("Translate"));
			mpInpUVAnimType->AddValue(_W("Sin"));
			mpInpUVAnimType->AddValue(_W("Rotate"));

			mpInpUVAnimAxis = CreateInputEnum(cVector3f(248, 14, 0.1f), _W("Axis"), "", tWStringList(), pGroup, 52);
			mpInpUVAnimAxis->AddValue(_W("X"));
			mpInpUVAnimAxis->AddValue(_W("Y"));
			mpInpUVAnimAxis->AddValue(_W("Z"));

			mpInpUVAnimSpeed = CreateInputNumber(cVector3f(310, 14, 0.1f), _W("Speed"), "", pGroup, 68, 0.1f);
			mpInpUVAnimAmp = CreateInputNumber(cVector3f(388, 14, 0.1f), _W("Amplitude"), "", pGroup, 74, 0.1f);
		}
		else
		{
			vPos = cVector3f(10,10,0.1f);

			// Animation selector
			mpInpUVAnimation = CreateInputEnum(vPos, _W("UV Animation"), "", tWStringList(), pGroup);

			// Add anim button
			mpBAddAnim = mpSet->CreateWidgetButton(vPos + cVector3f(0, mpInpUVAnimation->GetSize().y + 5,0), cVector2f(50,20), _W("Create"), pGroup);
			mpBAddAnim->AddCallback(eGuiMessage_ButtonPressed,this,kGuiCallback(ButtonPressed));

			// Remove anim button
			mpBRemAnim = mpSet->CreateWidgetButton(vPos + cVector3f(55,mpInpUVAnimation->GetSize().y + 5,0), cVector2f(50,20), _W("Delete"), pGroup);
			mpBRemAnim->AddCallback(eGuiMessage_ButtonPressed,this,kGuiCallback(ButtonPressed));

			vPos.x += mpInpUVAnimation->GetSize().x + 12;

			// Anim type
			mpInpUVAnimType = CreateInputEnum(vPos, _W("Anim Type"), "", tWStringList(), pGroup, 80);
			mpInpUVAnimType->AddValue(_W("Translate"));
			mpInpUVAnimType->AddValue(_W("Sin"));
			mpInpUVAnimType->AddValue(_W("Rotate"));

			vPos.x += mpInpUVAnimType->GetSize().x +5;

			// Axis
			mpInpUVAnimAxis = CreateInputEnum(vPos, _W("Axis"), "", tWStringList(), pGroup, 48);
			mpInpUVAnimAxis->AddValue(_W("X"));
			mpInpUVAnimAxis->AddValue(_W("Y"));
			mpInpUVAnimAxis->AddValue(_W("Z"));

			vPos.x += mpInpUVAnimAxis->GetSize().x +5;

			// Speed
			mpInpUVAnimSpeed = CreateInputNumber(vPos, _W("Speed"), "", pGroup, 56, 0.1f);

			vPos.x += mpInpUVAnimSpeed->GetSize().x +5;

			// Sin Amplitude
			mpInpUVAnimAmp = CreateInputNumber(vPos, _W("Amplitude"), "", pGroup, 56, 0.1f);

			vPos.x += mpInpUVAnimAmp->GetSize().x +5;
		}
	}


	pGroup = mpSet->CreateWidgetGroup(pGroup->GetLocalPosition() + cVector3f(0,pGroup->GetSize().y+10,0), cVector2f(420,380), _W("Texture Units"), pParent);
	pGroup->SetAccentColor(cColor(0.18f, 0.84f, 0.56f, 1.0f));
	mpGTextureUnits = pGroup;

	////////////////////////////////////////////////////
	// Texture Unit Panels
	{
		mpFUnits = mpSet->CreateWidgetFrame(cVector3f(130,10,0.1f), cVector2f(280,340),false, pGroup, false, true);

		mvUnitSwitches.resize(eMaterialTexture_LastEnum);
		mvUnitPanels.resize(eMaterialTexture_LastEnum);
		for(int i=0;i<eMaterialTexture_LastEnum;++i)
		{
			// Texture Unit Panel itself
			cTextureUnitPanel* pPanel = hplNew( cTextureUnitPanel,(this, (eMaterialTexture)i));
			pPanel->GetHandle()->SetVisible(false);
			pPanel->GetHandle()->SetEnabled(false);

			// Texture Unit switch
			cEditorInputBool* pSwitch = CreateInputBool(0,pPanel->mpLUnit->GetText(), "", pGroup);
			pSwitch->GetHandle()->SetVisible(false);
			pSwitch->GetHandle()->SetEnabled(false);

			mvUnitPanels[i] = pPanel;
			mvUnitSwitches[i] = pSwitch;
		}

		mpBAutoMatchMaps = mpSet->CreateWidgetButton(cVector3f(8, 210, 0.2f), cVector2f(116, 26), _W("Auto-Match"), pGroup);
		if(cGuiGfxElement* pWand = cToolhubTheme::LoadHiDpiIcon(mpEditor->GetEngine(), "ui_wand", cVector2f(13, 13)))
			mpBAutoMatchMaps->SetImage(pWand, false);
		mpBAutoMatchMaps->SetToolTip(_W("Auto-fill _nrm, _spec, _illum, _height, _alpha maps from the Diffuse texture's folder"));
		mpBAutoMatchMaps->SetToolTipEnabled(true);
		mpBAutoMatchMaps->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ButtonPressed));

		mpBReloadTextures = mpSet->CreateWidgetButton(cVector3f(8, 242, 0.2f), cVector2f(116, 24), _W("Reload Tex"), pGroup);
		if(cGuiGfxElement* pRel = cToolhubTheme::LoadHiDpiIcon(mpEditor->GetEngine(), "ui_reload", cVector2f(13, 13)))
			mpBReloadTextures->SetImage(pRel, false);
		mpBReloadTextures->SetToolTip(_W("Reload all texture files from disk to preview external edits"));
		mpBReloadTextures->SetToolTipEnabled(true);
		mpBReloadTextures->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ButtonPressed));
	}

	//////////////////////////////////////////////////////////
	// Material specific vars
	{
		pGroup = mpSet->CreateWidgetGroup(pGroup->GetLocalPosition() + cVector3f(0,pGroup->GetSize().y+10,0), cVector2f(880, 90), _W("Material Specific Variables"), pParent);
		pGroup->SetAccentColor(cColor(0.96f, 0.68f, 0.20f, 1.0f));
		mpGMaterialVars = pGroup;

		mpFMaterialVars = mpSet->CreateWidgetFrame(cVector3f(15,10,0.1f), cVector2f(860,75), false, pGroup, false, true);
	}

	if(mbStandAlone)
		UpdateStandAloneLayout();
}

//------------------------------------------------------------------------------------

void cEditorWindowMaterialEditor::UpdateStandAloneLayout()
{
	if(mbStandAlone==false || mpContentScrollFrame==NULL || mpGPreview==NULL)
		return;

	float fAvailW = mpContentScrollFrame->GetSize().x;
	float fAvailH = mpContentScrollFrame->GetSize().y;

	const float fPad = 12.0f;
	const float fColGap = 12.0f;
	const float fRowGap = 12.0f;

	// Left column: General, UV Animations, Texture Units, Material Specific Variables
	float fLeftW = cMath::Clamp(fAvailW * 0.44f, 490.0f, 620.0f);
	float fGenH = 114.0f;
	float fUVH = 98.0f;
	float fMatVarsH = cMath::Clamp(fAvailH * 0.18f, 120.0f, 180.0f);
	float fTexTop = fPad + fGenH + fRowGap + fUVH + fRowGap;
	float fTexH = cMath::Max(280.0f, fAvailH - fTexTop - fRowGap - fMatVarsH - fPad);

	mpGGeneral->SetPosition(cVector3f(fPad, fPad, 0.1f));
	mpGGeneral->SetSize(cVector2f(fLeftW, fGenH));

	mpGUVAnims->SetPosition(cVector3f(fPad, fPad + fGenH + fRowGap, 0.1f));
	mpGUVAnims->SetSize(cVector2f(fLeftW, fUVH));

	mpGTextureUnits->SetPosition(cVector3f(fPad, fTexTop, 0.1f));
	mpGTextureUnits->SetSize(cVector2f(fLeftW, fTexH));
	if(mpFUnits)
	{
		mpFUnits->SetPosition(cVector3f(132.0f, 14.0f, 0.1f));
		mpFUnits->SetSize(cVector2f(cMath::Max(200.0f, fLeftW - 144.0f), cMath::Max(160.0f, fTexH - 24.0f)));
	}

	float fMatVarsY = fTexTop + fTexH + fRowGap;
	mpGMaterialVars->SetPosition(cVector3f(fPad, fMatVarsY, 0.1f));
	mpGMaterialVars->SetSize(cVector2f(fLeftW, fMatVarsH));
	if(mpFMaterialVars)
	{
		mpFMaterialVars->SetPosition(cVector3f(12.0f, 14.0f, 0.1f));
		mpFMaterialVars->SetSize(cVector2f(cMath::Max(200.0f, fLeftW - 24.0f), cMath::Max(80.0f, fMatVarsH - 24.0f)));
	}

	// Right column: Large live 3D Preview filling remaining space
	float fRightX = fPad + fLeftW + fColGap;
	float fRightW = cMath::Max(460.0f, fAvailW - fRightX - fPad);
	float fPreviewH = cMath::Max(fMatVarsY + fMatVarsH - fPad, fAvailH - fPad * 2.0f);

	mpGPreview->SetPosition(cVector3f(fRightX, fPad, 0.1f));
	mpGPreview->SetSize(cVector2f(fRightW, fPreviewH));

	const float fControlsH = 144.0f;
	float fVpW = cMath::Max(260.0f, fRightW - 24.0f);
	float fVpH = cMath::Max(260.0f, fPreviewH - fControlsH - 26.0f);
	SetGuiViewportPos(cVector3f(12.0f, 14.0f, 0.1f));
	SetGuiViewportSize(cVector2f(fVpW, fVpH));

	float fCtrlY = 14.0f + fVpH + 10.0f;
	if(mpInpPreviewModel)
		mpInpPreviewModel->SetPosition(cVector3f(12.0f, fCtrlY, 0.1f));
	if(mpInpRotateModel)
		mpInpRotateModel->SetPosition(cVector3f(130.0f, fCtrlY + 18.0f, 0.1f));
	if(mpInpOrbitLight)
		mpInpOrbitLight->SetPosition(cVector3f(242.0f, fCtrlY + 18.0f, 0.1f));
	if(mpInpBGType)
		mpInpBGType->SetPosition(cVector3f(340.0f, fCtrlY, 0.1f));

	if(mpBAutoMatchMaps && mpBReloadTextures)
	{
		float fBtnY = cMath::Max(195.0f, fTexH - 64.0f);
		mpBAutoMatchMaps->SetPosition(cVector3f(8.0f, fBtnY, 0.2f));
		mpBReloadTextures->SetPosition(cVector3f(8.0f, fBtnY + 30.0f, 0.2f));
	}

	float fRow2Y = fCtrlY + 48.0f;
	if(mpInpBGCubeMap)
		mpInpBGCubeMap->SetPosition(cVector3f(12.0f, fRow2Y, 0.1f));
	if(mpInpBGColor)
		mpInpBGColor->SetPosition(cVector3f(216.0f, fRow2Y + 16.0f, 0.1f));

	float fRow3Y = fRow2Y + 50.0f;
	if(mpInpFixedLightColor)
		mpInpFixedLightColor->SetPosition(cVector3f(12.0f, fRow3Y, 0.1f));
	if(mpInpMovableLightColor)
		mpInpMovableLightColor->SetPosition(cVector3f(216.0f, fRow3Y, 0.1f));

	SetPreviewUpdated();
}

//------------------------------------------------------------------------------------

void cEditorWindowMaterialEditor::PostInitLayout()
{
	if(!msInitMatFile.empty())
	{
		tWString sInitDir = cString::GetFilePathW(msInitMatFile);
		if(!sInitDir.empty())
			mpEditor->GetEngine()->GetResources()->AddResourceDir(sInitDir, false);
	}
	if(msInitMatFile==_W("") || LoadMaterial(msInitMatFile)==false) 
		Reset();
}

void cEditorWindowMaterialEditor::OnChangeSize()
{
	if(mbStandAlone && mpStandAloneMenu)
	{
		mpStandAloneMenu->SetSize(cVector2f(mvSize.x, mpStandAloneMenu->GetSize().y));
		if(mpLblActiveFile)
		{
			float fMenuW = mpStandAloneMenu->GetSize().x;
			float fMenuH = mpStandAloneMenu->GetSize().y;
			float fLblW = cMath::Clamp(fMenuW - 140.0f, 160.0f, 460.0f);
			mpLblActiveFile->SetPosition(cVector3f(fMenuW - fLblW - 14.0f, (fMenuH - 16.0f) * 0.5f, 0.5f));
			mpLblActiveFile->SetSize(cVector2f(fLblW, 16.0f));
		}
		if(mpContentScrollFrame)
		{
			float fMenuBottom = mpStandAloneMenu->GetLocalPosition().y + mpStandAloneMenu->GetSize().y + 2.0f;
			mpContentScrollFrame->SetPosition(cVector3f(0, fMenuBottom, 0.05f));
			mpContentScrollFrame->SetSize(cVector2f(mvSize.x, cMath::Max(100.0f, mvSize.y - fMenuBottom)));
			UpdateStandAloneLayout();
		}
	}
}

//------------------------------------------------------------------------------------

void cEditorWindowMaterialEditor::OnSetActive(bool abX)
{
	if(mbStandAlone)
	{
		SetViewportActive(abX);
		return;
	}
	iEditorWindowPopUp::OnSetActive(abX);
}

//------------------------------------------------------------------------------------

void cEditorWindowMaterialEditor::OnUpdate(float afTimeStep)
{
	/////////////////////////////////////////////////////
	// Update window caption
	tWString sFile = _W("Unnamed material");
	if(msMatFilename!=_W(""))
		sFile = cString::GetFileNameW(msMatFilename);
	SetWindowCaption(sFile + _W(" - HPL Material Editor"));

	/////////////////////////////////////////////////////
	// Update type, physics material and blend mode
	const tWString& sType = mpMaterial->GetType();
	const tWString& sMat = mpMaterial->GetPhysicsMat();
	const tWString& sBlendMode = mpMaterial->GetBlendMode();
	((iEditorInput*)mpInpMatType)->SetValue(sType, false);
	mpInpDepthTest->SetValue(mpMaterial->GetDepthTest(), false);
	((iEditorInput*)mpInpPhysicsMat)->SetValue(sMat, false);
	((iEditorInput*)mpInpBlendMode)->SetValue(sBlendMode,false);

	// Update panels
	SetUpUnits();
	SetUpPanels();
	SetUpVars();
	
	/////////////////////////////////////////////////////
	// Update animation stuff
	int lSelectedAnim = mpInpUVAnimation->GetValue();
	mpInpUVAnimation->ClearValues();
	for(int i=0;i<mpMaterial->GetUVAnimNum();++i)
	{
		cMaterialUvAnimation* pAnim = mpMaterial->GetUVAnim(i);
		mpInpUVAnimation->AddValue(_W("Anim") + cString::ToStringW((float)i,0));
	}
	if(lSelectedAnim==-1 || lSelectedAnim>=mpInpUVAnimation->GetNumValues())
		lSelectedAnim = mpInpUVAnimation->GetNumValues()-1;
	
	mpInpUVAnimation->SetValue(lSelectedAnim,false);
	UpdateUVAnimInputs();
	
	//////////////////////////////////////////////////////
	// Update preview controls
	mpInpBGColor->SetValue(mpMatWorld->GetSkyBoxColor(), false);
	mpInpFixedLightColor->SetValue(mpFixedLight->GetDiffuseColor(), false);
	mpInpMovableLightColor->SetValue(mpMovableLight->GetDiffuseColor(), false);
}

//------------------------------------------------------------------------------------

bool cEditorWindowMaterialEditor::OnViewportUpdate(const cGuiMessageData& aData)
{
	if(mbPreviewNeedsUpdate)
	{
		mbPreviewNeedsUpdate=false;
		UpdatePreview(mpMaterial->GetPreviewMaterial());
	}

	float fDt = cMath::Clamp(aData.mfVal > 0.0f ? aData.mfVal : (1.0f / 60.0f), 0.0005f, 0.1f);
	if(mbRotationEnabled && mpCurrentPreviewEntity)
	{
		mmtxRotation = cMath::MatrixMul(cMath::MatrixRotate(cVector3f(0, 0.55f * fDt, 0), eEulerRotationOrder_XYZ), mmtxRotation);
		mpCurrentPreviewEntity->SetMatrix(mmtxRotation);
	}
	if(mbOrbitLightEnabled && mpMovableLight)
	{
		mfLightOrbitAngle += 1.35f * fDt;
		if(mfLightOrbitAngle > k2Pif) mfLightOrbitAngle -= k2Pif;
		mpMovableLight->SetPosition(cVector3f(cosf(mfLightOrbitAngle) * 2.6f, 0.75f + sinf(mfLightOrbitAngle * 2.0f) * 0.55f, sinf(mfLightOrbitAngle) * 2.6f));
	}
	return true;
}

//------------------------------------------------------------------------------------

bool cEditorWindowMaterialEditor::OnViewportMouseMove(const cGuiMessageData& aData)
{
	cVector2f vRel = aData.mvRel*0.01f;
	if(mbMoveCamera)
	{
		mCamera.UpdateCamera(vRel);
	}
	if(mbMoveLight)
	{
		cVector2f vSphCoords = cMath::GetSphericalCoordsFromPoint3D(0, mpMovableLight->GetWorldPosition());
		vSphCoords += cVector2f(vRel.y, -vRel.x);
		vSphCoords.x = cMath::Clamp(vSphCoords.x, 0.01f, kPif-0.01f);
		mpMovableLight->SetPosition(cMath::GetPoint3DFromSphericalCoords(0, 2.5f, vSphCoords));
	}
	return true;
}

//------------------------------------------------------------------------------------

bool cEditorWindowMaterialEditor::OnViewportMouseDown(const cGuiMessageData& aData)
{
	if(aData.mlVal&eGuiMouseButton_Left)
	{
		mCamera.SetTumbleActive(true);
		mbMoveCamera = true;
	}
	if(aData.mlVal&eGuiMouseButton_Right)
	{
		mbMoveLight = true;
		// Auto-pause Orbit Light so manual right-drag light placement stays where you put it!
		if(mbOrbitLightEnabled)
		{
			mbOrbitLightEnabled = false;
			if(mpInpOrbitLight) mpInpOrbitLight->SetValue(false, false);
		}
	}
	if((aData.mlVal&eGuiMouseButton_WheelUp) || (aData.mlVal&eGuiMouseButton_WheelDown))
	{
		cVector2f vZoom = 0;
		if(aData.mlVal & eGuiMouseButton_WheelUp)
			vZoom=-1;
		if(aData.mlVal & eGuiMouseButton_WheelDown)
			vZoom=1;

		if(vZoom!=0)
		{
			mCamera.Zoom(vZoom,true);
			mCamera.UpdateCamera(0);
		}
	}

	return true;
}

//------------------------------------------------------------------------------------

bool cEditorWindowMaterialEditor::OnViewportMouseUp(const cGuiMessageData& aData)
{
	if(aData.mlVal&eGuiMouseButton_Left)
	{
		mCamera.SetTumbleActive(false);
		mbMoveCamera = false;
	}
	if(aData.mlVal&eGuiMouseButton_Right)
	{
		mbMoveLight = false;
	}
	return true;
}

//------------------------------------------------------------------------------------

bool cEditorWindowMaterialEditor::MenuCallback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget==mpMenuNew)
	{
		Command_New();
	}
	if(apWidget==mpMenuOpen)
	{
		Command_Open();
	}
	else if(apWidget==mpMenuSave)
	{
		Command_Save();
	}
	else if(apWidget==mpMenuSaveAs)
	{
		Command_SaveAs();
	}
	else if(apWidget==mpMenuExit)
	{
		if(mbStandAlone)
			mpEditor->Command_Exit();
		else
			SetActive(false);
	}

	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowMaterialEditor, MenuCallback);

//------------------------------------------------------------------------------------

bool cEditorWindowMaterialEditor::WindowSpecificInputCallback(iEditorInput* apInput)
{
	cTextureUnitPanel* pPanel = (cTextureUnitPanel*)apInput->GetUserData();
	if(pPanel)
	{
		bool bRes = pPanel->PanelSpecificInputCallback(apInput);
		MarkMaterialModified();
		return bRes;
	}

	/////////////////////////////////////
	// Material type
	if(apInput==mpInpMatType)
	{
		mpMaterial->SetType(mpInpMatType->GetEnumValue(mpInpMatType->GetValue()));
		SetUpUnits();
		SetUpPanels();
		SetUpVars();
		MarkMaterialModified();
	}
	/////////////////////////////////////
	// Depth Test
	else if(apInput==mpInpDepthTest)
	{
		mpMaterial->SetDepthTest(mpInpDepthTest->GetValue());
		MarkMaterialModified();
	}
	/////////////////////////////////////
	// Physics material
	else if(apInput==mpInpPhysicsMat)
	{
		int lItem = mpInpPhysicsMat->GetValue();
		mpMaterial->SetPhysicsMaterial(mpInpPhysicsMat->GetEnumValue(lItem));
		MarkMaterialModified();
	}
	/////////////////////////////////////
	// Blend mode
	else if(apInput==mpInpBlendMode)
	{
		mpMaterial->SetBlendMode(mpInpBlendMode->GetEnumValue(mpInpBlendMode->GetValue()));
		MarkMaterialModified();
	}
	/////////////////////////////////////
	// UV Animation
	else if(apInput==mpInpUVAnimation)
	{
		UpdateUVAnimInputs();
	}
	/////////////////////////////////////
	// UV Animation Type
	else if(apInput==mpInpUVAnimType)
	{
		cMaterialUvAnimation* pAnim = mpMaterial->GetUVAnim(mpInpUVAnimation->GetValue());
		if(pAnim)
			pAnim->mType = (eMaterialUvAnimation)mpInpUVAnimType->GetValue();
		mpMaterial->SetUpdated();
		MarkMaterialModified();
	}
	/////////////////////////////////////
	// UV Animation Axis
	else if(apInput==mpInpUVAnimAxis)
	{
		cMaterialUvAnimation* pAnim = mpMaterial->GetUVAnim(mpInpUVAnimation->GetValue());
		if(pAnim)
			pAnim->mAxis = (eMaterialAnimationAxis)mpInpUVAnimAxis->GetValue();
		mpMaterial->SetUpdated();
		MarkMaterialModified();
	}
	/////////////////////////////////////
	// UV Animation Speed
	else if(apInput==mpInpUVAnimSpeed)
	{
		cMaterialUvAnimation* pAnim = mpMaterial->GetUVAnim(mpInpUVAnimation->GetValue());
		if(pAnim)
			pAnim->mfSpeed = mpInpUVAnimSpeed->GetValue();
		mpMaterial->SetUpdated();
		MarkMaterialModified();
	}
	/////////////////////////////////////
	// UV Animation Amplitude
	else if(apInput==mpInpUVAnimAmp)
	{
		cMaterialUvAnimation* pAnim = mpMaterial->GetUVAnim(mpInpUVAnimation->GetValue());
		if(pAnim)
			pAnim->mfAmp = mpInpUVAnimAmp->GetValue();
		mpMaterial->SetUpdated();
		MarkMaterialModified();
	}
	/////////////////////////////////////
	// Preview Model
	else if(apInput==mpInpPreviewModel)
	{
		if(mpCurrentPreviewEntity)
		{
			mpCurrentPreviewEntity->SetVisible(false);
			mpCurrentPreviewEntity->SetActive(false);
		}

		int lModelIdx = mpInpPreviewModel->GetValue();
		if(lModelIdx >= 0 && lModelIdx < (int)mvPreviewEntities.size())
		{
			mpCurrentPreviewEntity = mvPreviewEntities[lModelIdx];
			mpCurrentPreviewEntity->SetVisible(true);
			mpCurrentPreviewEntity->SetActive(true);
		}
		else
		{
			mpCurrentPreviewEntity = NULL;
		}
	}
	/////////////////////////////////////
	// Background Type
	else if(apInput==mpInpBGType)
	{
		// CubeMap
		if(mpInpBGType->GetValue()==0)
		{
			iTexture* pTexture = NULL;
			if(cEditorHelper::LoadTextureResource( eEditorTextureResourceType_CubeMap, cString::To8Char(mpInpBGCubeMap->GetValue()), &pTexture))
			{
				mpMatWorld->SetSkyBox(pTexture,true);
				mpMatWorld->SetSkyBoxColor(cColor(1));
			}
			else
				mpInpBGType->SetValue(1);
		}
		// Flat
		else
		{
			mpMatWorld->SetSkyBox(NULL, true);
			mpMatWorld->SetSkyBoxColor(mpInpBGColor->GetValue());
		}
	}
	/////////////////////////////////////
	// Background Color
	else if(apInput==mpInpBGColor)
	{
		if(mpInpBGType->GetValue()==1)
			mpMatWorld->SetSkyBoxColor(mpInpBGColor->GetValue());
	}
	/////////////////////////////////////
	// Background CubeMap
	else if(apInput==mpInpBGCubeMap)
	{
		if(mpInpBGType->GetValue()==0)
		{
			iTexture* pTexture = NULL;
			if(cEditorHelper::LoadTextureResource(eEditorTextureResourceType_CubeMap, cString::To8Char(mpInpBGCubeMap->GetValue()), &pTexture))
			{
				mpMatWorld->SetSkyBox(pTexture, true);
				mpMatWorld->SetSkyBoxColor(cColor(1));
			}
		}
	}
	/////////////////////////////////////
	// Preview Model Rotate & Light Orbit
	else if(apInput==mpInpRotateModel)
	{
		mbRotationEnabled = mpInpRotateModel->GetValue();
	}
	else if(apInput==mpInpOrbitLight)
	{
		mbOrbitLightEnabled = mpInpOrbitLight->GetValue();
	}
	/////////////////////////////////////
	// Fixed Light Color
	else if(apInput==mpInpFixedLightColor)
	{
		mpFixedLight->SetDiffuseColor(mpInpFixedLightColor->GetValue());
	}
	/////////////////////////////////////
	// Movable Light Color
	else if(apInput==mpInpMovableLightColor)
	{
		mpMovableLight->SetDiffuseColor(mpInpMovableLightColor->GetValue());
	}
	else
	{
		/////////////////////////////////////
		// Texture Panel Inputs
		bool bInputInTexturePanels=false;
		for(int i=0;i<(int)mvUnitSwitches.size();++i)
		{
			if(apInput==mvUnitSwitches[i])
			{
				cTextureWrapper* pTexWrapper = mpMaterial->GetTextureWrapper((eMaterialTexture)i);
				pTexWrapper->SetEnabled(mvUnitSwitches[i]->GetValue());
				SetUpPanels();
				MarkMaterialModified();
				bInputInTexturePanels=true;
				break;
			}
		}
		if(bInputInTexturePanels==false)
		{
			mpMaterial->SetUpdated();
			MarkMaterialModified();
		}
	}

	SetPreviewUpdated();

	return true;
}

//------------------------------------------------------------------------------------
