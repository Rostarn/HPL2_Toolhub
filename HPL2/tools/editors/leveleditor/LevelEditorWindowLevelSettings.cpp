/*
 * Copyright © 2009-2020 Frictional Games
 * Copyright © 2026 HPL2_Toolhub Contributors
 *
 * This file is part of HPL2_Toolhub (derived from Amnesia: The Dark Descent).
 *
 * HPL2_Toolhub is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * HPL2_Toolhub is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with HPL2_Toolhub.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "LevelEditorWindowLevelSettings.h"
#include "LevelEditorActions.h"
#include "../common/EditorWorld.h"
#include "../common/EntityWrapperDecal.h"
#include "../common/EntityWrapperLight.h"
#include "../common/EntityWrapperLightBox.h"
#include "../common/EditorAction.h"
#include "../common/EditorActionEntity.h"

#include <cstdio>

//---------------------------------------------------------------------------------

namespace
{
	struct sAtmospherePreset
	{
		const wchar_t* mpName;
		const wchar_t* mpDesc;
		bool mbFogActive;
		bool mbFogCulling;
		float mfFogStart;
		float mfFogEnd;
		float mfFogExp;
		cColor mFogColor;
		cColor mAmbientColor;
		cColor mSkyboxColor;
	};

	static const sAtmospherePreset gvMoodPresets[] =
	{
		{
			L"Mansion Candlelight",
			L"Warm moody amber haze & soft dark sepia ambient. Classic Brennenburg halls & studies.",
			true, true, 4.0f, 34.0f, 1.15f,
			cColor(0.08f, 0.06f, 0.045f, 1.0f),
			cColor(0.11f, 0.09f, 0.075f, 1.0f),
			cColor(0.08f, 0.06f, 0.045f, 1.0f)
		},
		{
			L"Damp Cellar",
			L"Close oppressive slate-green mist with chilly low ambient. Great for wine cellars & prisons.",
			true, true, 2.0f, 22.0f, 1.35f,
			cColor(0.055f, 0.075f, 0.07f, 1.0f),
			cColor(0.07f, 0.095f, 0.105f, 1.0f),
			cColor(0.05f, 0.07f, 0.065f, 1.0f)
		},
		{
			L"Foggy Courtyard (Moonlit)",
			L"Cool silver-blue midnight fog & moonlight ambient for rainy exteriors and towers.",
			true, true, 5.0f, 42.0f, 1.0f,
			cColor(0.08f, 0.11f, 0.16f, 1.0f),
			cColor(0.10f, 0.135f, 0.20f, 1.0f),
			cColor(0.07f, 0.10f, 0.16f, 1.0f)
		},
		{
			L"Deep Cistern",
			L"Dense teal-blue underwater vault atmosphere with tight visibility and heavy falloff.",
			true, true, 1.5f, 20.0f, 1.5f,
			cColor(0.04f, 0.09f, 0.11f, 1.0f),
			cColor(0.06f, 0.12f, 0.145f, 1.0f),
			cColor(0.035f, 0.08f, 0.10f, 1.0f)
		},
		{
			L"Shadow Nightmare",
			L"Suffocating crimson-black dread with very near fog. Ideal for Shadow encounters & sanity drops.",
			true, true, 1.0f, 16.0f, 1.6f,
			cColor(0.11f, 0.025f, 0.03f, 1.0f),
			cColor(0.11f, 0.04f, 0.045f, 1.0f),
			cColor(0.09f, 0.02f, 0.025f, 1.0f)
		},
		{
			L"Clear Neutral (No Fog)",
			L"Disables Global Fog and sets clean neutral low-light ambient for custom per-room lighting.",
			false, false, 10.0f, 80.0f, 1.0f,
			cColor(0.0f, 0.0f, 0.0f, 1.0f),
			cColor(0.16f, 0.16f, 0.17f, 1.0f),
			cColor(0.05f, 0.05f, 0.06f, 1.0f)
		}
	};

	static const int kMoodPresetCount = (int)(sizeof(gvMoodPresets) / sizeof(gvMoodPresets[0]));
}

//---------------------------------------------------------------------------------

cLevelEditorWindowLevelSettings::cLevelEditorWindowLevelSettings(iEditorBase* apEditor)
	: iEditorWindowPopUp(apEditor, "LevelSettings", true, false, true, cVector2f(460, 290))
{
	mpInpSkyboxActive = NULL;
	mpInpSkyboxTexture = NULL;
	mpInpSkyboxColor = NULL;
	mpInpFogActive = NULL;
	mpInpFogCulling = NULL;
	mpInpFogStart = NULL;
	mpInpFogEnd = NULL;
	mpInpFogFallOffExp = NULL;
	mpInpFogColor = NULL;
	mpInpGlobalMaxDecalTris = NULL;
	mpBResetDecals = NULL;

	mpLBMoodPresets = NULL;
	mpLblMoodDesc = NULL;
	mpChkApplyAmbientBox = NULL;
	mpBtnApplyMood = NULL;
	mpLblMoodStatus = NULL;
}

cLevelEditorWindowLevelSettings::~cLevelEditorWindowLevelSettings()
{
}

//---------------------------------------------------------------------------------

void cLevelEditorWindowLevelSettings::OnUpdate(float afTimeStep)
{
	iEditorWorld* pWorld = mpEditor->GetEditorWorld();

	////////////////////////////////////////////////////////
	// SkyBox parameters
	mpInpSkyboxActive->SetValue(pWorld->GetSkyboxActive(), false);
	mpInpSkyboxTexture->SetValue(cString::To16Char(pWorld->GetSkyboxTexture()), false);
	mpInpSkyboxColor->SetValue(pWorld->GetSkyboxColor(), false);

	////////////////////////////////////////////////////////
	// Global Fog parameters
	mpInpFogActive->SetValue(pWorld->GetFogActive(), false);
	mpInpFogCulling->SetValue(pWorld->GetFogCulling(), false);
	mpInpFogStart->SetValue(pWorld->GetFogStart(), false);
	mpInpFogEnd->SetValue(pWorld->GetFogEnd(), false);
	mpInpFogFallOffExp->SetValue(pWorld->GetFogFalloffExp(), false);
	mpInpFogColor->SetValue(pWorld->GetFogColor(), false);

	////////////////////////////////////////////////////////
	// Global Decal parameters
	mpInpGlobalMaxDecalTris->SetValue((float)cEntityWrapperTypeDecal::GetGlobalMaxTriangles(), false);
}

//---------------------------------------------------------------------------------

void cLevelEditorWindowLevelSettings::OnInitLayout()
{
	iEditorWindowPopUp::OnInitLayout();
	mpWindow->SetText(_W("Level Settings & Atmosphere"));

	cWidgetTabFrame* pTabFrame = mpSet->CreateWidgetTabFrame(cVector3f(10, 35, 0.1f), mvSize - cVector2f(20, 45), _W(""), mpWindow);

	////////////////////////////////////////////////////////
	// Mood Presets tab (Atmosphere 1-click setup!)
	cWidgetTab* pTabMood = pTabFrame->AddTab(_W("Mood Presets"));
	{
		float fInnerW = pTabFrame->GetSize().x - 24.0f;
		float fListW = 190.0f;
		float fRightX = 12.0f + fListW + 12.0f;
		float fRightW = fInnerW - fListW - 12.0f;

		mpLBMoodPresets = mpSet->CreateWidgetListBox(cVector3f(10, 10, 0.5f), cVector2f(fListW, 184.0f), pTabMood);
		mpLBMoodPresets->SetBackgroundZ(0.001f);
		for(int i = 0; i < kMoodPresetCount; ++i)
			mpLBMoodPresets->AddItem(gvMoodPresets[i].mpName);
		mpLBMoodPresets->SetSelectedItem(0, false, false);
		mpLBMoodPresets->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(MoodPreset_SelectionChange));

		mpLblMoodDesc = mpSet->CreateWidgetLabel(cVector3f(fRightX, 12, 0.1f), cVector2f(fRightW, 92.0f), _W(""), pTabMood);
		mpLblMoodDesc->SetWordWrap(true);
		mpLblMoodDesc->SetDefaultFontSize(cVector2f(11.0f, 11.0f));

		mpChkApplyAmbientBox = mpSet->CreateWidgetCheckBox(cVector3f(fRightX, 112, 0.1f), cVector2f(fRightW, 20.0f), _W("Update/create Ambient BoxLight"), pTabMood);
		mpChkApplyAmbientBox->SetChecked(true, false);
		mpChkApplyAmbientBox->SetToolTip(_W("Updates the largest BoxLight in the map (or creates one if none exists) to match the preset"));
		mpChkApplyAmbientBox->SetToolTipEnabled(true);

		mpBtnApplyMood = mpSet->CreateWidgetButton(cVector3f(fRightX, 140, 0.1f), cVector2f(fRightW, 28.0f), _W("Apply Mood Preset"), pTabMood);
		mpBtnApplyMood->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(MoodPreset_Apply));

		mpLblMoodStatus = mpSet->CreateWidgetLabel(cVector3f(fRightX, 174, 0.1f), cVector2f(fRightW, 22.0f), _W("100% undoable (Ctrl+Z)"), pTabMood);
		mpLblMoodStatus->SetDefaultFontSize(cVector2f(10.5f, 10.5f));

		UpdateMoodPresetInfo();
	}

	////////////////////////////////////////////////////////
	// SkyBox parameters tab
	cWidgetTab* pTab = pTabFrame->AddTab(_W("SkyBox"));
	cVector3f vPos = cVector3f(12, 14, 0.1f);

	mpInpSkyboxActive = CreateInputBool(vPos, _W("Active"), "", pTab);
	vPos.y += mpInpSkyboxActive->GetSize().y + 12;
	mpInpSkyboxColor = CreateInputColorFrame(vPos, _W("Color"), "", pTab);
	vPos.y += mpInpSkyboxColor->GetSize().y + 12;
	mpInpSkyboxTexture = CreateInputFile(vPos, _W("Texture"), "", pTab, 220.0f);
	mpInpSkyboxTexture->SetBrowserType(eEditorResourceType_Texture);
	mpInpSkyboxTexture->SetBrowserSubType(eEditorTextureResourceType_CubeMap);
	mpInpSkyboxTexture->SetLayoutStyle(eEditorInputLayoutStyle_RowLabelOnLeft);
	mpInpSkyboxTexture->UpdateLayout();

	////////////////////////////////////////////////////////
	// Global Fog parameters tab
	pTab = pTabFrame->AddTab(_W("Fog"));
	vPos = cVector3f(12, 14, 0.1f);

	mpInpFogActive = CreateInputBool(vPos, _W("Active"), "", pTab);
	vPos.y += mpInpFogActive->GetSize().y + 10;
	mpInpFogCulling = CreateInputBool(vPos, _W("Culling"), "", pTab);

	vPos = mpInpFogActive->GetPosition() + cVector3f(mpInpFogActive->GetSize().x + 36, -4, 0);
	mpInpFogStart = CreateInputNumber(vPos, _W("Start"), "", pTab, 62, 1);
	mpInpFogStart->SetLayoutStyle(eEditorInputLayoutStyle_RowLabelOnLeft);
	mpInpFogStart->UpdateLayout();
	mpInpFogEnd = CreateInputNumber(vPos + cVector3f(mpInpFogStart->GetSize().x + 14, 0, 0), _W("End"), "", pTab, 62, 1);
	mpInpFogEnd->SetLayoutStyle(eEditorInputLayoutStyle_RowLabelOnLeft);
	mpInpFogEnd->UpdateLayout();
	vPos.y += mpInpFogEnd->GetSize().y + 10;
	mpInpFogFallOffExp = CreateInputNumber(vPos, _W("Falloff Exp"), "", pTab, 62, 0.1f);
	mpInpFogFallOffExp->SetLayoutStyle(eEditorInputLayoutStyle_RowLabelOnLeft);
	mpInpFogFallOffExp->UpdateLayout();

	vPos.y += mpInpFogFallOffExp->GetSize().y + 10;
	mpInpFogColor = CreateInputColorFrame(vPos, _W("Color"), "", pTab);

	////////////////////////////////////////////////////////
	// Global decal parameters tab
	pTab = pTabFrame->AddTab(_W("Decals"));
	vPos = cVector3f(12, 14, 0.1f);

	mpInpGlobalMaxDecalTris = CreateInputNumber(vPos, _W("Global Max Triangles per decal"), "", pTab, 70, 10.0f);
	mpInpGlobalMaxDecalTris->SetLowerBound(true, 0.0f);

	vPos.y += mpInpGlobalMaxDecalTris->GetSize().y + 12;
	mpBResetDecals = mpSet->CreateWidgetButton(vPos, cVector2f(170, 26), _W("Reset created decals"), pTab);
	mpBResetDecals->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ResetDecals));
}

//---------------------------------------------------------------------------------

void cLevelEditorWindowLevelSettings::UpdateMoodPresetInfo()
{
	if(mpLBMoodPresets == NULL || mpLblMoodDesc == NULL) return;
	int lIdx = mpLBMoodPresets->GetSelectedItem();
	if(lIdx < 0 || lIdx >= kMoodPresetCount) lIdx = 0;

	const sAtmospherePreset& p = gvMoodPresets[lIdx];
	char szDetail[256];
	if(p.mbFogActive)
	{
		snprintf(szDetail, sizeof(szDetail), "\n\nFog: %.1fm -> %.1fm (Exp %.2f)",
			p.mfFogStart, p.mfFogEnd, p.mfFogExp);
	}
	else
	{
		snprintf(szDetail, sizeof(szDetail), "\n\nFog: Disabled");
	}

	mpLblMoodDesc->SetText(tWString(p.mpDesc) + cString::To16Char(szDetail));
}

//---------------------------------------------------------------------------------

bool cLevelEditorWindowLevelSettings::MoodPreset_SelectionChange(iWidget* apWidget, const cGuiMessageData& aData)
{
	UpdateMoodPresetInfo();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowLevelSettings, MoodPreset_SelectionChange);

//---------------------------------------------------------------------------------

bool cLevelEditorWindowLevelSettings::MoodPreset_Apply(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpEditor == NULL || mpEditor->GetEditorWorld() == NULL || mpLBMoodPresets == NULL)
		return true;

	int lIdx = mpLBMoodPresets->GetSelectedItem();
	if(lIdx < 0 || lIdx >= kMoodPresetCount) return true;

	const sAtmospherePreset& p = gvMoodPresets[lIdx];
	iEditorWorld* pWorld = mpEditor->GetEditorWorld();

	// Exit Fullbright Builder Mode if active so the user immediately sees the applied atmosphere!
	if(pWorld->GetFullbrightMode())
		pWorld->SetFullbrightMode(false);

	cEditorActionCompoundAction* pComp = hplNew(cEditorActionCompoundAction, ("Apply Atmosphere Mood Preset"));

	pComp->AddAction(hplNew(cLevelEditorActionSetFogBoolProperty, (pWorld, eFogBoolProp_Active, p.mbFogActive)));
	pComp->AddAction(hplNew(cLevelEditorActionSetFogBoolProperty, (pWorld, eFogBoolProp_Culling, p.mbFogCulling)));
	pComp->AddAction(hplNew(cLevelEditorActionSetFogFloatProperty, (pWorld, eFogFloatProp_Start, p.mfFogStart)));
	pComp->AddAction(hplNew(cLevelEditorActionSetFogFloatProperty, (pWorld, eFogFloatProp_End, p.mfFogEnd)));
	pComp->AddAction(hplNew(cLevelEditorActionSetFogFloatProperty, (pWorld, eFogFloatProp_FalloffExp, p.mfFogExp)));
	pComp->AddAction(hplNew(cLevelEditorActionSetFogColor, (pWorld, p.mFogColor)));
	pComp->AddAction(hplNew(cLevelEditorActionSetSkyboxColor, (pWorld, p.mSkyboxColor)));

	tWString sBoxNote = _W("");
	if(mpChkApplyAmbientBox && mpChkApplyAmbientBox->IsChecked())
	{
		// Find the largest existing BoxLight in the map
		cEntityWrapperLightBox* pLargestBox = NULL;
		float fLargestVol = -1.0f;

		tEntityWrapperMap& mapEnts = pWorld->GetEntities();
		for(tEntityWrapperMapIt it = mapEnts.begin(); it != mapEnts.end(); ++it)
		{
			iEntityWrapper* pEnt = it->second;
			if(pEnt && pEnt->GetTypeID() == eEditorEntityType_Light)
			{
				iEntityWrapperLight* pLight = static_cast<iEntityWrapperLight*>(pEnt);
				if(pLight->GetLightType() == eEditorEntityLightType_Box)
				{
					cEntityWrapperLightBox* pBox = static_cast<cEntityWrapperLightBox*>(pLight);
					cVector3f vSz = pBox->GetSize();
					float fVol = cMath::Abs(vSz.x * vSz.y * vSz.z);
					if(fVol > fLargestVol)
					{
						fLargestVol = fVol;
						pLargestBox = pBox;
					}
				}
			}
		}

		if(pLargestBox)
		{
			iEditorAction* pColAct = pLargestBox->CreateSetPropertyActionColor(eLightCol_Diffuse, p.mAmbientColor);
			if(pColAct) pComp->AddAction(pColAct);
			sBoxNote = _W(" + updated BoxLight");
		}
		else
		{
			// Find the BoxLight entity type and create an ambient BoxLight covering the map
			iEntityWrapperType* pBoxType = NULL;
			for(int i = 0; i < pWorld->GetEntityTypeNum(); ++i)
			{
				iEntityWrapperType* pT = pWorld->GetEntityType(i);
				if(pT && pT->GetID() == eEditorEntityType_Light &&
				   static_cast<iEntityWrapperTypeLight*>(pT)->GetLightType() == eEditorEntityLightType_Box)
				{
					pBoxType = pT;
					break;
				}
			}

			if(pBoxType)
			{
				cVector3f vCenter(0, 4.0f, 0);
				cVector3f vSize(60.0f, 24.0f, 60.0f);
				// Fit loosely around existing map geometry if present
				cVector3f vMin(1e9f), vMax(-1e9f);
				bool bAnyPos = false;
				for(tEntityWrapperMapIt it = mapEnts.begin(); it != mapEnts.end(); ++it)
				{
					if(it->second)
					{
						cVector3f vp = it->second->GetPosition();
						vMin = cMath::Vector3Min(vMin, vp);
						vMax = cMath::Vector3Max(vMax, vp);
						bAnyPos = true;
					}
				}
				if(bAnyPos)
				{
					vCenter = (vMin + vMax) * 0.5f;
					cVector3f vSpan = (vMax - vMin) + cVector3f(24.0f, 16.0f, 24.0f);
					vSize = cVector3f(cMath::Max(40.0f, vSpan.x), cMath::Max(20.0f, vSpan.y), cMath::Max(40.0f, vSpan.z));
				}

				iEntityWrapperData* pBoxData = pBoxType->CreateData();
				pBoxData->SetID(pWorld->GetFreeID());
				pBoxData->SetName(pWorld->GenerateName("BoxLight_Ambient"));
				pBoxData->SetVec3f(eObjVec3f_Position, vCenter);
				pBoxData->SetVec3f(eObjVec3f_Scale, vSize);
				pBoxData->SetVec3f(eLightBoxVec3f_Size, vSize);
				pBoxData->SetColor(eLightCol_Diffuse, p.mAmbientColor);
				pBoxData->SetInt(eLightBoxInt_BlendFunc, (int)eLightBoxBlendFunc_Replace);
				pComp->AddAction(hplNew(cEditorActionObjectCreate, (pWorld, pBoxData)));
				sBoxNote = _W(" + created Ambient BoxLight");
			}
		}
	}

	mpEditor->AddAction(pComp);
	OnUpdate(0);
	if(mpLblMoodStatus)
		mpLblMoodStatus->SetText(_W("Applied ") + tWString(p.mpName) + sBoxNote);

	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowLevelSettings, MoodPreset_Apply);

//---------------------------------------------------------------------------------

void cLevelEditorWindowLevelSettings::OnSetActive(bool abX)
{
	iEditorWindowPopUp::OnSetActive(abX);

	if(abX)
		OnUpdate(0);
}

//---------------------------------------------------------------------------------

bool cLevelEditorWindowLevelSettings::WindowSpecificInputCallback(iEditorInput* apInput)
{
	iEditorWorld* pWorld = mpEditor->GetEditorWorld();
	iEditorAction* pAction = NULL;

	if(apInput==mpInpSkyboxActive)
		pAction = hplNew(cLevelEditorActionSetSkyboxActive,(pWorld, mpInpSkyboxActive->GetValue()));
	else if(apInput==mpInpSkyboxTexture)
		pAction = hplNew(cLevelEditorActionSetSkyboxTexture,(pWorld, cString::To8Char(mpInpSkyboxTexture->GetValue())));
	else if(apInput==mpInpSkyboxColor)
		pAction = hplNew(cLevelEditorActionSetSkyboxColor,(pWorld, mpInpSkyboxColor->GetValue()));

	else if(apInput==mpInpFogActive)
		pAction = hplNew(cLevelEditorActionSetFogBoolProperty,(pWorld, eFogBoolProp_Active, mpInpFogActive->GetValue()));
	else if(apInput==mpInpFogCulling)
		pAction = hplNew(cLevelEditorActionSetFogBoolProperty,(pWorld, eFogBoolProp_Culling, mpInpFogCulling->GetValue()));
	else if(apInput==mpInpFogStart)
		pAction = hplNew(cLevelEditorActionSetFogFloatProperty,(pWorld, eFogFloatProp_Start, mpInpFogStart->GetValue()));
	else if(apInput==mpInpFogEnd)
		pAction = hplNew(cLevelEditorActionSetFogFloatProperty,(pWorld, eFogFloatProp_End, mpInpFogEnd->GetValue()));
	else if(apInput==mpInpFogFallOffExp)
		pAction = hplNew(cLevelEditorActionSetFogFloatProperty,(pWorld, eFogFloatProp_FalloffExp, mpInpFogFallOffExp->GetValue()));
	else if(apInput==mpInpFogColor)
		pAction = hplNew(cLevelEditorActionSetFogColor,(pWorld, mpInpFogColor->GetValue()));

	else if(apInput==mpInpGlobalMaxDecalTris)
		cEntityWrapperTypeDecal::SetGlobalMaxTriangles((int)mpInpGlobalMaxDecalTris->GetValue());

    mpEditor->AddAction(pAction);

	return true;
}

//---------------------------------------------------------------------------------

bool cLevelEditorWindowLevelSettings::ResetDecals(iWidget* apWidget, const cGuiMessageData& aData)
{
	iEditorWorld* pWorld = mpEditor->GetEditorWorld();
	iEntityWrapperType* pDecalType = pWorld->GetEntityTypeByID(eEditorEntityType_Decal);
	iProp* pPropMaxTris = pDecalType->GetPropInt(eDecalInt_MaxTris);

	tIntList lstDecalIDs;

	////////////////////////////////////////////////
	// Filter decals from other entities
	const tEntityWrapperMap& mapEntities = pWorld->GetEntities();
	tEntityWrapperMap::const_iterator it = mapEntities.begin();
	for(;it!=mapEntities.end();++it)
	{
		iEntityWrapper* pEnt = it->second;
		if(pEnt->GetTypeID()!=eEditorEntityType_Decal)
			continue;

		lstDecalIDs.push_back(pEnt->GetID());
	}

	if(lstDecalIDs.empty())
		return true;

	iEditorAction* pAction = hplNew(cEditorActionObjectSetProperty<int>,(pWorld, lstDecalIDs, pPropMaxTris, -1));
	mpEditor->AddAction(pAction);

	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowLevelSettings, ResetDecals);

//---------------------------------------------------------------------------------
