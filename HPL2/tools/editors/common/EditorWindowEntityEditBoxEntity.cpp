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

#include "EditorWindowEntityEditBoxEntity.h"

#include "EntityWrapperEntity.h"
#include "EntityWrapperLight.h"

#include "EditorEditModeSelect.h"
#include "EditorWorld.h"
#include "EditorVar.h"
#include "EditorAction.h"

//----------------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////////

//----------------------------------------------------------------------------

cEditorWindowEntityEditBoxEntity::cEditorWindowEntityEditBoxEntity(cEditorEditModeSelect* apEditMode, cEntityWrapperEntity* apObject) : cEditorWindowEntityEditBoxUserDefinedEntity(apEditMode, apObject)
{
	mpEntity = apObject;
	mpTabGeneral = NULL;
	mpTabEntity = NULL;
	mpTabLight = NULL;
	mpInpFile = NULL;

	mpFLight = NULL;
	mpLblLightStatus = NULL;
	mpBtnCreateLight = NULL;
	mpBtnPickLight = NULL;
	mpBtnSelectLight = NULL;
	mpBtnUnlinkLight = NULL;
	mpGroupLightProps = NULL;

	mpInpSyncLampLight = NULL;
	mpInpLightActive = NULL;
	mpInpLightDiffuse = NULL;
	mpInpLightRadius = NULL;
	mpInpLightPos = NULL;
	mpInpLightShadows = NULL;
	mpInpLightFlicker = NULL;
	mpInpLightFlickerOffRadius = NULL;
	mpInpLightFlickerOffColor = NULL;
	mpInpLampConnAmount = NULL;
}

//----------------------------------------------------------------------------

cEditorWindowEntityEditBoxEntity::~cEditorWindowEntityEditBoxEntity()
{
}

//----------------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////////

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxEntity::IsLampEntity() const
{
	return (mpEntity != NULL && mpEntity->GetVar(_W("ConnectedLight")) != NULL);
}

//----------------------------------------------------------------------------

iEntityWrapperLight* cEditorWindowEntityEditBoxEntity::GetConnectedPointLight() const
{
	if(!IsLampEntity() || mpEditor == NULL || mpEditor->GetEditorWorld() == NULL)
		return NULL;

	cEditorVarInstance* pVar = mpEntity->GetVar(_W("ConnectedLight"));
	if(pVar == NULL || pVar->GetValue().empty())
		return NULL;

	tString sLightName = cString::To8Char(pVar->GetValue());
	iEntityWrapper* pEnt = mpEditor->GetEditorWorld()->GetEntityByName(sLightName);
	if(pEnt && pEnt->GetTypeID() == eEditorEntityType_Light)
		return (iEntityWrapperLight*)pEnt;

	return NULL;
}

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxEntity::Create()
{
	mpTabGeneral = mpTabs->AddTab(_W("General"));
	mpTabEntity = mpTabs->AddTab(_W("Entity"));

	////////////////////////////////////////
	// Properties in Tab 'General'
	AddPropertyName(mpTabGeneral);
	AddPropertyActive(mpTabGeneral);
	AddPropertyPosition(mpTabGeneral);
	AddPropertyRotation(mpTabGeneral);
	AddPropertyScale(mpTabGeneral);

	cVector3f vPos = cVector3f(10,10,0.1f);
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

	mpInpFile = CreateInputFile(vPos, _W("Entity File"), "", mpTabGeneral, 100);
	mpInpFile->SetBrowserType(eEditorResourceType_EntityFile);

	mpBtnEditModel = NULL;
	if(mpEditor->GetToolhubHost())
	{
		vPos.y += mpInpFile->GetSize().y + 8;
		mpBtnEditModel = mpSet->CreateWidgetButton(vPos, cVector2f(164, 24), _W("Edit in Model Editor"), mpTabGeneral);
		mpBtnEditModel->SetDefaultFontSize(cVector2f(11.5f, 11.5f));
		mpBtnEditModel->SetToolTip(_W("Open this entity's .ent file directly in the Model Editor tab"));
		mpBtnEditModel->SetToolTipEnabled(true);
		mpBtnEditModel->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(OpenInModelEditor_Pressed));
	}

	////////////////////////////////////////
	// Properties in Tab 'Entity'
	AddInputs(mpTabEntity, cVector3f(10, 10, 0.1f));

	////////////////////////////////////////
	// Synced PointLight Tab (Lamp entities)
	if(IsLampEntity())
	{
		mpTabLight = mpTabs->AddTab(_W("Light"));
		BuildLightTab();
	}
}

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxEntity::BuildLightTab()
{
	if(mpTabLight == NULL) return;

	mpFLight = mpSet->CreateWidgetFrame(cVector3f(4, 4, 0.1f), cVector2f(218, 460), false, mpTabLight, false, true);
	mpFLight->SetDrawBackground(false);

	float fY = 6.0f;
	const float fX = 4.0f;
	const float fW = 166.0f;

	mpLblLightStatus = mpSet->CreateWidgetLabel(cVector3f(fX, fY, 0.1f), cVector2f(fW, 18.0f), _W("Not connected to a PointLight"), mpFLight);
	mpLblLightStatus->SetDefaultFontSize(cVector2f(11.5f, 11.5f));
	fY += 22.0f;

	// Action buttons when NOT connected
	mpBtnCreateLight = mpSet->CreateWidgetButton(cVector3f(fX, fY, 0.1f), cVector2f(fW, 24.0f), _W("+ Create & Connect PointLight"), mpFLight);
	mpBtnCreateLight->SetDefaultFontSize(cVector2f(11.5f, 11.5f));
	mpBtnCreateLight->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(LightActionButton_Pressed));
	mpBtnCreateLight->SetToolTip(_W("Spawn a PointLight right above this lamp and link it automatically"));
	mpBtnCreateLight->SetToolTipEnabled(true);

	mpBtnPickLight = mpSet->CreateWidgetButton(cVector3f(fX, fY + 28.0f, 0.1f), cVector2f(fW, 24.0f), _W("Pick Existing Light in Viewport"), mpFLight);
	mpBtnPickLight->SetDefaultFontSize(cVector2f(11.5f, 11.5f));
	mpBtnPickLight->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(LightActionButton_Pressed));

	// Compact row of 3 buttons when CONNECTED
	float fBtnW = (fW - 8.0f) / 3.0f;
	mpBtnSelectLight = mpSet->CreateWidgetButton(cVector3f(fX, fY, 0.1f), cVector2f(fBtnW, 22.0f), _W("Select"), mpFLight);
	mpBtnSelectLight->SetDefaultFontSize(cVector2f(11.0f, 11.0f));
	mpBtnSelectLight->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(LightActionButton_Pressed));
	mpBtnSelectLight->SetToolTip(_W("Select the connected PointLight in the viewport"));
	mpBtnSelectLight->SetToolTipEnabled(true);

	mpBtnUnlinkLight = mpSet->CreateWidgetButton(cVector3f(fX + (fBtnW + 4.0f) * 2.0f, fY, 0.1f), cVector2f(fBtnW, 22.0f), _W("Unlink"), mpFLight);
	mpBtnUnlinkLight->SetDefaultFontSize(cVector2f(11.0f, 11.0f));
	mpBtnUnlinkLight->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(LightActionButton_Pressed));
	mpBtnUnlinkLight->SetToolTip(_W("Disconnect this lamp from the PointLight"));
	mpBtnUnlinkLight->SetToolTipEnabled(true);

	// Connected PointLight editable controls group
	mpGroupLightProps = mpSet->CreateWidgetDummy(cVector3f(fX, fY + 28.0f, 0.1f), mpFLight);

	cVector3f vP(0, 0, 0.1f);

	mpInpSyncLampLight = CreateInputBool(vP, _W("Sync Lamp Active/Lit -> Light"), "", mpGroupLightProps);
	mpInpSyncLampLight->SetValue(true, false);
	vP.y += mpInpSyncLampLight->GetSize().y + 6.0f;

	mpInpLightActive = CreateInputBool(vP, _W("Light Active"), "", mpGroupLightProps);
	vP.y += mpInpLightActive->GetSize().y + 6.0f;

	mpInpLightDiffuse = CreateInputColorFrame(vP, _W("Base Diffuse"), "", mpGroupLightProps);
	if(mpInpLightDiffuse && mpInpLightDiffuse->GetHandle())
	{
		mpInpLightDiffuse->GetHandle()->SetToolTip(_W("Base light color when lamp is OFF. Keep black (0,0,0,0) so Conn. Amount controls brightness cleanly in-game!"));
		mpInpLightDiffuse->GetHandle()->SetToolTipEnabled(true);
	}
	vP.y += mpInpLightDiffuse->GetSize().y + 6.0f;

	mpInpLightRadius = CreateInputNumber(vP, _W("Radius"), "", mpGroupLightProps, 70, 0.25f);
	mpInpLightRadius->SetLowerBound(true, 0.05f);

	mpInpLampConnAmount = CreateInputNumber(cVector3f(92.0f, vP.y, 0.1f), _W("Conn. Amount"), "", mpGroupLightProps, 70, 0.1f);
	mpInpLampConnAmount->SetLowerBound(true, 0.0f);
	vP.y += mpInpLightRadius->GetSize().y + 8.0f;

	mpInpLightPos = CreateInputVec3(vP, _W("Light Position"), "", mpGroupLightProps, 52, tWStringList(), eEditorInputLayoutStyle_RowLabelOnTop, 0.1f);
	vP.y += mpInpLightPos->GetSize().y + 8.0f;

	mpInpLightShadows = CreateInputBool(vP, _W("Cast Shadows"), "", mpGroupLightProps);
	vP.y += mpInpLightShadows->GetSize().y + 6.0f;

	mpInpLightFlicker = CreateInputBool(vP, _W("Flicker Active"), "", mpGroupLightProps);
	vP.y += mpInpLightFlicker->GetSize().y + 6.0f;

	mpInpLightFlickerOffRadius = CreateInputNumber(vP, _W("Flicker Off Radius"), "", mpGroupLightProps, 70, 0.1f);
	mpInpLightFlickerOffRadius->SetLowerBound(true, 0.0f);
	vP.y += mpInpLightFlickerOffRadius->GetSize().y + 6.0f;

	mpInpLightFlickerOffColor = CreateInputColorFrame(vP, _W("Flicker Off Color"), "", mpGroupLightProps);

	UpdateLightTab();
}

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxEntity::UpdateEditBoxHeight()
{
	cEditorWindowEntityEditBoxUserDefinedEntity::UpdateEditBoxHeight();

	if(mpFLight && mpTabs)
	{
		cVector2f vTabsSize = mpTabs->GetSize();
		cVector2f vFrameSize(cMath::Max(60.0f, vTabsSize.x - 10.0f), cMath::Max(60.0f, vTabsSize.y - 38.0f));
		mpFLight->SetSize(vFrameSize);
	}
}

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxEntity::UpdateLightTab()
{
	if(mpTabLight == NULL || mpFLight == NULL) return;

	iEntityWrapperLight* pLight = GetConnectedPointLight();
	bool bHasLight = (pLight != NULL);

	const float fX = 6.0f;
	const float fW = 194.0f;
	const float fBtnY = 28.0f;
	const float fBtnW = (fW - 8.0f) / 3.0f;

	if(bHasLight)
	{
		mpLblLightStatus->SetText(_W("Linked: ") + cString::To16Char(pLight->GetName()));

		mpBtnCreateLight->SetVisible(false);
		mpBtnCreateLight->SetEnabled(false);

		mpBtnSelectLight->SetVisible(true);
		mpBtnSelectLight->SetEnabled(true);

		mpBtnPickLight->SetText(_W("Change"));
		mpBtnPickLight->SetPosition(cVector3f(fX + fBtnW + 4.0f, fBtnY, 0.1f));
		mpBtnPickLight->SetSize(cVector2f(fBtnW, 22.0f));
		mpBtnPickLight->SetVisible(true);
		mpBtnPickLight->SetEnabled(true);

		mpBtnUnlinkLight->SetVisible(true);
		mpBtnUnlinkLight->SetEnabled(true);

		mpGroupLightProps->SetVisible(true);
		mpGroupLightProps->SetEnabled(true);

		mpInpLightActive->SetValue(pLight->IsActive(), false);
		mpInpLightDiffuse->SetValue(pLight->GetDiffuseColor(), false);
		mpInpLightRadius->SetValue(pLight->GetRadius(), false);
		mpInpLightPos->SetValue(pLight->GetPosition(), false);

		// In HPL2, only SpotLights can cast real-time shadows (PointLights & BoxLights cannot!)
		bool bCanCastShadows = (pLight->GetLightType() == eEditorEntityLightType_Spot);
		mpInpLightShadows->SetValue(bCanCastShadows ? pLight->GetCastShadows() : false, false);
		mpInpLightShadows->GetHandle()->SetVisible(bCanCastShadows);
		mpInpLightShadows->GetHandle()->SetEnabled(bCanCastShadows);

		float fFlickerY = mpInpLightPos->GetPosition().y + mpInpLightPos->GetSize().y + 8.0f;
		if(bCanCastShadows)
		{
			mpInpLightShadows->SetPosition(cVector3f(0.0f, fFlickerY, 0.1f));
			fFlickerY += mpInpLightShadows->GetSize().y + 6.0f;
		}
		mpInpLightFlicker->SetPosition(cVector3f(0.0f, fFlickerY, 0.1f));
		fFlickerY += mpInpLightFlicker->GetSize().y + 6.0f;
		mpInpLightFlickerOffRadius->SetPosition(cVector3f(0.0f, fFlickerY, 0.1f));
		fFlickerY += mpInpLightFlickerOffRadius->GetSize().y + 6.0f;
		mpInpLightFlickerOffColor->SetPosition(cVector3f(0.0f, fFlickerY, 0.1f));

		mpInpLightFlicker->SetValue(pLight->GetFlickerActive(), false);
		mpInpLightFlickerOffRadius->SetValue(pLight->GetFlickerOffRadius(), false);
		mpInpLightFlickerOffColor->SetValue(pLight->GetFlickerOffColor(), false);

		cEditorVarInstance* pAmtVar = mpEntity->GetVar(_W("ConnectionLightAmount"));
		if(pAmtVar && mpInpLampConnAmount)
		{
			float fAmt = cString::ToFloat(cString::To8Char(pAmtVar->GetValue()).c_str(), 0.0f);
			mpInpLampConnAmount->SetValue(fAmt, false);
			mpInpLampConnAmount->GetHandle()->SetVisible(true);
			mpInpLampConnAmount->GetHandle()->SetEnabled(true);
		}
		else if(mpInpLampConnAmount)
		{
			mpInpLampConnAmount->GetHandle()->SetVisible(false);
			mpInpLampConnAmount->GetHandle()->SetEnabled(false);
		}
	}
	else
	{
		cEditorVarInstance* pVar = mpEntity->GetVar(_W("ConnectedLight"));
		if(pVar && !pVar->GetValue().empty())
			mpLblLightStatus->SetText(_W("Missing light: ") + pVar->GetValue());
		else
			mpLblLightStatus->SetText(_W("Not connected to a PointLight"));

		mpBtnCreateLight->SetVisible(true);
		mpBtnCreateLight->SetEnabled(true);

		mpBtnPickLight->SetText(_W("Pick Existing Light in Viewport"));
		mpBtnPickLight->SetPosition(cVector3f(fX, fBtnY + 28.0f, 0.1f));
		mpBtnPickLight->SetSize(cVector2f(fW, 24.0f));
		mpBtnPickLight->SetVisible(true);
		mpBtnPickLight->SetEnabled(true);

		mpBtnSelectLight->SetVisible(false);
		mpBtnSelectLight->SetEnabled(false);

		mpBtnUnlinkLight->SetVisible(false);
		mpBtnUnlinkLight->SetEnabled(false);

		mpGroupLightProps->SetVisible(false);
		mpGroupLightProps->SetEnabled(false);
	}
}

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxEntity::VarInputCallback(iEditorVarInput* apInput)
{
	// Sync Lamp "Lit" toggle -> Connected PointLight Active state when sync is enabled
	if(IsLampEntity() && mpInpSyncLampLight && mpInpSyncLampLight->GetValue() &&
	   apInput && apInput->GetVar() && apInput->GetVar()->GetName() == _W("Lit"))
	{
		iEntityWrapperLight* pLight = GetConnectedPointLight();
		if(pLight)
		{
			tWString sVal = apInput->GetInput()->GetValue();
			bool bLit = (cString::ToLowerCaseW(sVal) == _W("true") || sVal == _W("1"));

			cEditorActionCompoundAction* pCompound = hplNew(cEditorActionCompoundAction, ("Set Lamp Lit & Connected Light"));
			iEditorAction* pLampAct = mpEntity->CreateActionSetUserVariable(_W("Lit"), sVal);
			if(pLampAct) pCompound->AddAction(pLampAct);

			// Only toggle Light Active when Base Diffuse is non-black; black-base connected lights
			// stay Active=true so in-game tinderboxes can ignite them while EditorWorld previews Lit=false as dark!
			cColor baseCol = pLight->GetDiffuseColor();
			bool bIsBlackBase = (baseCol.r + baseCol.g + baseCol.b) <= 0.01f;
			if(!bIsBlackBase && pLight->IsActive() != bLit)
			{
				iEditorAction* pLightAct = pLight->CreateSetPropertyActionBool(eObjBool_Active, bLit);
				if(pLightAct) pCompound->AddAction(pLightAct);
			}

			if(!pCompound->IsEmpty())
			{
				mpEditor->AddAction(pCompound);
				mpEditor->SetLayoutNeedsUpdate(true);
			}
			else
			{
				hplDelete(pCompound);
			}
			return true;
		}
	}

	return cEditorWindowEntityEditBoxUserDefinedEntity::VarInputCallback(apInput);
}

//----------------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////////
// PROTECTED METHODS
//////////////////////////////////////////////////////////////////////////////

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxEntity::LightActionButton_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpEditMode == NULL) return true;

	if(apWidget == mpBtnCreateLight)
	{
		mpEditMode->CreateAndConnectPointLightForLamp();
		UpdateLightTab();
	}
	else if(apWidget == mpBtnPickLight)
	{
		mpEditMode->StartLampConnectMode();
	}
	else if(apWidget == mpBtnSelectLight)
	{
		iEntityWrapperLight* pLight = GetConnectedPointLight();
		if(pLight)
		{
			tIntList lstIDs(1, pLight->GetID());
			mpEditor->AddAction(mpEditMode->CreateSelectEntityAction(lstIDs, eSelectActionType_Select));
		}
	}
	else if(apWidget == mpBtnUnlinkLight)
	{
		mpEditMode->ApplyLampLightConnection(NULL);
		UpdateLightTab();
	}

	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxEntity, LightActionButton_Pressed);

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxEntity::OpenInModelEditor_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpEntity == NULL || mpEditor == NULL || mpEditor->GetToolhubHost() == NULL)
		return true;

	tString sFile;
	if(mpEntity->GetProperty(eEntityStr_Filename, sFile) && !sFile.empty())
	{
		tString sNorm = cString::ReplaceCharTo(sFile, "\\", "/");
		tWString sFull = cString::To16Char(sNorm);
		if(!cPlatform::FileExists(sFull))
		{
			tWString sWD = cString::AddSlashAtEndW(mpEditor->GetWorkingDir()) + sFull;
			if(cPlatform::FileExists(sWD)) sFull = sWD;
		}
		if(!cPlatform::FileExists(sFull))
			sFull = mpEditor->GetEngine()->GetResources()->GetFileSearcher()->GetFilePath(sNorm);
		if(!cPlatform::FileExists(sFull))
			sFull = mpEditor->GetEngine()->GetResources()->GetFileSearcher()->GetFilePath(cString::GetFileName(sNorm));
		if(!sFull.empty() && cPlatform::FileExists(sFull))
			mpEditor->GetToolhubHost()->OpenFileInToolhub(sFull);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxEntity, OpenInModelEditor_Pressed);

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxEntity::WindowSpecificInputCallback(iEditorInput* apInput)
{
	if(apInput == mpInpFile)
	{
		mpEditor->AddAction(mpEntity->CreateSetPropertyActionString(eEntityStr_Filename, cString::To8Char(mpInpFile->GetFullPath())));
		return true;
	}

	// Sync Lamp Active checkbox -> Connected PointLight Active when enabled
	if(apInput == mpInpActive && IsLampEntity() && mpInpSyncLampLight && mpInpSyncLampLight->GetValue())
	{
		iEntityWrapperLight* pLight = GetConnectedPointLight();
		if(pLight)
		{
			bool bActive = mpInpActive->GetValue();
			cEditorActionCompoundAction* pCompound = hplNew(cEditorActionCompoundAction, ("Set Lamp & Light Active"));
			iEditorAction* pLampAct = mpEntity->CreateSetPropertyActionBool(eObjBool_Active, bActive);
			if(pLampAct) pCompound->AddAction(pLampAct);
			if(pLight->IsActive() != bActive)
			{
				iEditorAction* pLightAct = pLight->CreateSetPropertyActionBool(eObjBool_Active, bActive);
				if(pLightAct) pCompound->AddAction(pLightAct);
			}
			if(!pCompound->IsEmpty())
			{
				mpEditor->AddAction(pCompound);
				mpEditor->SetLayoutNeedsUpdate(true);
			}
			else
			{
				hplDelete(pCompound);
			}
			return true;
		}
	}

	// Synced PointLight controls in the Light tab
	if(mpTabLight != NULL)
	{
		if(apInput == mpInpSyncLampLight)
			return true;

		if(apInput == mpInpLampConnAmount)
		{
			tWString sVal = cString::ToStringW(mpInpLampConnAmount->GetValue());
			iEditorAction* pAction = mpEntity->CreateActionSetUserVariable(_W("ConnectionLightAmount"), sVal);
			if(pAction)
			{
				mpEditor->AddAction(pAction);
				mpEditor->SetLayoutNeedsUpdate(true);
			}
			return true;
		}

		iEntityWrapperLight* pLight = GetConnectedPointLight();
		if(pLight)
		{
			iEditorAction* pAction = NULL;
			if(apInput == mpInpLightActive)
				pAction = pLight->CreateSetPropertyActionBool(eObjBool_Active, mpInpLightActive->GetValue());
			else if(apInput == mpInpLightDiffuse)
				pAction = pLight->CreateSetPropertyActionColor(eLightCol_Diffuse, mpInpLightDiffuse->GetValue());
			else if(apInput == mpInpLightRadius)
				pAction = pLight->CreateSetPropertyActionFloat(eLightFloat_Radius, mpInpLightRadius->GetValue());
			else if(apInput == mpInpLightPos)
				pAction = pLight->CreateSetPropertyActionVector3f(eObjVec3f_Position, mpInpLightPos->GetValue());
			else if(apInput == mpInpLightShadows)
				pAction = pLight->CreateSetPropertyActionBool(eLightBool_CastShadows, mpInpLightShadows->GetValue());
			else if(apInput == mpInpLightFlicker)
				pAction = pLight->CreateSetPropertyActionBool(eLightBool_FlickerActive, mpInpLightFlicker->GetValue());
			else if(apInput == mpInpLightFlickerOffRadius)
				pAction = pLight->CreateSetPropertyActionFloat(eLightFloat_FlickerOffRadius, mpInpLightFlickerOffRadius->GetValue());
			else if(apInput == mpInpLightFlickerOffColor)
				pAction = pLight->CreateSetPropertyActionColor(eLightCol_FlickerOff, mpInpLightFlickerOffColor->GetValue());

			if(pAction)
			{
				mpEditor->AddAction(pAction);
				return true;
			}
		}
	}

	return cEditorWindowEntityEditBox::WindowSpecificInputCallback(apInput);
}

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxEntity::OnUpdate(float afTimeStep)
{
	if(mpEntity->GetTypeChanged())
	{
		SetRefreshInputs();
		mpEntity->SetTypeChanged(false);
	}

	cEditorWindowEntityEditBoxUserDefinedEntity::OnUpdate(afTimeStep);

	mpInpFile->SetValue(cString::To16Char(mpEntity->GetFilename()), false);
	mpInpFile->GetInputWidget()->SetToolTip(mpEditor->GetPathRelToWD(mpInpFile->GetFullPath()));

	if(mpTabLight)
		UpdateLightTab();
}

//----------------------------------------------------------------------------
