/*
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

#include "ModelEditorWindowModelDoctor.h"
#include "ModelEditor.h"
#include "ModelEditorWorld.h"

#include "../common/EditorActionEntity.h"
#include "../common/EditorEditModeSelect.h"
#include "../common/EditorSelection.h"
#include "../common/EditorUserClassDefinitionManager.h"
#include "../common/EditorVar.h"
#include "../common/EditorWindowViewport.h"
#include "../common/EntityWrapper.h"
#include "../common/EntityWrapperBody.h"
#include "../common/EntityWrapperBodyShape.h"
#include "../common/EntityWrapperJoint.h"
#include "../common/EntityWrapperSubMesh.h"
#include "../common/EngineEntity.h"

#include <cstdio>

//--------------------------------------------------------------------

namespace
{
	static tString LowerStr(const tString& asIn)
	{
		return cString::ToLowerCase(asIn);
	}

	static bool IsDynamicClass(const tString& asType, const tString& asSubType)
	{
		tString t = LowerStr(asType);
		tString st = LowerStr(asSubType);
		if(t == "item") return true;
		if(t == "swingdoor" || t == "lever" || t == "wheel" || t == "multislider" ||
		   t == "slidedoor" || t == "moveobject" || t == "chest" || t == "chair")
			return true;
		if(t == "object")
		{
			if(st == "grab" || st == "push" || st == "slide" || st == "swingdoor" ||
			   st == "lever" || st == "wheel" || st == "multislider" || st == "slidedoor" ||
			   st == "chair" || st == "moveobject" || st == "chest")
				return true;
		}
		return false;
	}

	static bool NeedsHingeJoint(const tString& asType, const tString& asSubType)
	{
		tString t = LowerStr(asType);
		tString st = LowerStr(asSubType);
		if(t == "swingdoor" || t == "lever" || t == "wheel" || t == "chest") return true;
		return (t == "object" && (st == "swingdoor" || st == "lever" || st == "wheel" || st == "chest"));
	}

	static bool NeedsSliderJoint(const tString& asType, const tString& asSubType)
	{
		tString t = LowerStr(asType);
		tString st = LowerStr(asSubType);
		if(t == "multislider" || t == "slidedoor") return true;
		return (t == "object" && (st == "slide" || st == "multislider" || st == "slidedoor"));
	}
}

//--------------------------------------------------------------------

cModelEditorWindowModelDoctor::cModelEditorWindowModelDoctor(cModelEditor* apEditor)
	: iEditorWindowPopUp(apEditor, "Model Doctor Window", true, true, false, cVector2f(780, 560))
{
	mpModelEditor = apEditor;
	mpHeaderCard = NULL;
	mpHeaderAccent = NULL;
	mpLblTitle = NULL;
	mpLblSummary = NULL;
	mpBtnFilterAll = NULL;
	mpBtnFilterErrors = NULL;
	mpBtnFilterWarnings = NULL;
	mpBtnRescan = NULL;
	mpLstIssues = NULL;
	mpDetailFrame = NULL;
	mpLblDetailTitle = NULL;
	mpLblDetailBody = NULL;
	mpBtnSelectObj = NULL;
	mpBtnAutoFix = NULL;
	mpBtnClose = NULL;
	mlFilterMode = 0;
	mlErrorCount = 0;
	mlWarnCount = 0;
}

//--------------------------------------------------------------------

cModelEditorWindowModelDoctor::~cModelEditorWindowModelDoctor()
{
}

//--------------------------------------------------------------------

void cModelEditorWindowModelDoctor::OnInitLayout()
{
	iEditorWindowPopUp::OnInitLayout();
	mpWindow->SetText(_W("Model Doctor - Entity Health & Physics Validator"));

	const float fWinW = mpWindow->GetSize().x;
	const float fWinH = mpWindow->GetSize().y;
	const float fPad = 14.0f;
	const float fW = fWinW - fPad * 2.0f;

	float fY = 30.0f;

	// Header summary card
	mpHeaderCard = mpSet->CreateWidgetFrame(cVector3f(fPad, fY, 0.1f), cVector2f(fW, 56.0f), true, mpWindow);
	mpHeaderCard->SetDrawBackground(true);

	mpHeaderAccent = mpSet->CreateWidgetFrame(cVector3f(0.0f, 0.0f, 0.2f), cVector2f(4.0f, 56.0f), false, mpHeaderCard);
	mpHeaderAccent->SetDrawBackground(true);

	mpLblTitle = mpSet->CreateWidgetLabel(cVector3f(14.0f, 8.0f, 0.2f), cVector2f(fW - 28.0f, 18.0f),
		_W("Entity Diagnostic Scan"), mpHeaderCard);
	mpLblTitle->SetDefaultFontSize(cVector2f(12.5f));

	mpLblSummary = mpSet->CreateWidgetLabel(cVector3f(14.0f, 29.0f, 0.2f), cVector2f(fW - 28.0f, 18.0f),
		_W("Scanning model..."), mpHeaderCard);
	mpLblSummary->SetDefaultFontSize(cVector2f(11.0f));
	fY += 64.0f;

	// Filter bar
	mpBtnFilterAll = mpSet->CreateWidgetButton(cVector3f(fPad, fY, 0.2f), cVector2f(98.0f, 25.0f), _W("All (0)"), mpWindow, true);
	mpBtnFilterAll->SetPressed(true, false);
	mpBtnFilterAll->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(FilterBtn_Pressed));

	mpBtnFilterErrors = mpSet->CreateWidgetButton(cVector3f(fPad + 104.0f, fY, 0.2f), cVector2f(108.0f, 25.0f), _W("Errors (0)"), mpWindow, true);
	mpBtnFilterErrors->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(FilterBtn_Pressed));

	mpBtnFilterWarnings = mpSet->CreateWidgetButton(cVector3f(fPad + 218.0f, fY, 0.2f), cVector2f(124.0f, 25.0f), _W("Warnings (0)"), mpWindow, true);
	mpBtnFilterWarnings->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(FilterBtn_Pressed));

	mpBtnRescan = mpSet->CreateWidgetButton(cVector3f(fPad + fW - 104.0f, fY, 0.2f), cVector2f(104.0f, 25.0f), _W("Re-Scan"), mpWindow);
	mpBtnRescan->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ActionBtn_Pressed));
	fY += 33.0f;

	// Multi-column issues table (z = 1.0f so item text renders cleanly above background)
	const float fListH = fWinH - fY - 122.0f;
	mpLstIssues = mpSet->CreateWidgetMultiPropertyListBox(cVector3f(fPad, fY, 1.0f), cVector2f(fW, fListH), mpWindow);
	mpLstIssues->AddColumn("Severity", 0, eFontAlign_Left);
	mpLstIssues->SetColumnWidth(0, 78.0f);
	mpLstIssues->AddColumn("Category", 1, eFontAlign_Left);
	mpLstIssues->SetColumnWidth(1, 102.0f);
	mpLstIssues->AddColumn("Object", 2, eFontAlign_Left);
	mpLstIssues->SetColumnWidth(2, 155.0f);
	mpLstIssues->AddColumn("Issue", 3, eFontAlign_Left);
	mpLstIssues->SetColumnWidth(3, fW - 78.0f - 102.0f - 155.0f - 20.0f);
	mpLstIssues->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(List_SelectionChange));
	mpLstIssues->AddCallback(eGuiMessage_SelectionDoubleClick, this, kGuiCallback(List_DoubleClick));
	fY += fListH + 8.0f;

	// Selected issue detail box
	mpDetailFrame = mpSet->CreateWidgetFrame(cVector3f(fPad, fY, 0.2f), cVector2f(fW, 68.0f), true, mpWindow);
	mpDetailFrame->SetDrawBackground(true);

	mpLblDetailTitle = mpSet->CreateWidgetLabel(cVector3f(12.0f, 7.0f, 0.2f), cVector2f(fW - 24.0f, 17.0f),
		_W("Select an issue to inspect recommended fix"), mpDetailFrame);
	mpLblDetailTitle->SetDefaultFontSize(cVector2f(12.0f));

	mpLblDetailBody = mpSet->CreateWidgetLabel(cVector3f(12.0f, 26.0f, 0.2f), cVector2f(fW - 24.0f, 38.0f),
		_W("Double-click any issue row to select and focus that Body, Joint, Shape, or SubMesh in the viewport."), mpDetailFrame);
	mpLblDetailBody->SetDefaultFontSize(cVector2f(11.0f));
	mpLblDetailBody->SetWordWrap(true);
	fY += 76.0f;

	// Footer buttons
	mpBtnSelectObj = mpSet->CreateWidgetButton(cVector3f(fPad, fY, 0.2f), cVector2f(152.0f, 28.0f), _W("Select & Focus Object"), mpWindow);
	mpBtnSelectObj->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ActionBtn_Pressed));

	mpBtnAutoFix = mpSet->CreateWidgetButton(cVector3f(fPad + 160.0f, fY, 0.2f), cVector2f(166.0f, 28.0f), _W("Auto-Fix Safe Issues"), mpWindow);
	mpBtnAutoFix->SetToolTip(_W("Automatically fixes missing physics materials, zero mass on dynamic bodies, MainPhysicsBody mismatches, and unattached submeshes (when 1 body exists)"));
	mpBtnAutoFix->SetToolTipEnabled(true);
	mpBtnAutoFix->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ActionBtn_Pressed));

	mpBtnClose = mpSet->CreateWidgetButton(cVector3f(fPad + fW - 96.0f, fY, 0.2f), cVector2f(96.0f, 28.0f), _W("Close"), mpWindow);
	mpBtnClose->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ActionBtn_Pressed));

	ApplyThemeColors();
}

//--------------------------------------------------------------------

void cModelEditorWindowModelDoctor::OnSetActive(bool abX)
{
	iEditorWindowPopUp::OnSetActive(abX);
	if(abX)
	{
		ApplyThemeColors();
		RunScan();
	}
}

//--------------------------------------------------------------------

void cModelEditorWindowModelDoctor::ApplyThemeColors()
{
	if(mpSet == NULL || mpSet->GetSkin() == NULL || mpSet->GetSkin()->IsModernDarkTheme() == false)
		return;

	const cGuiSkinThemeColors& tc = mpSet->GetSkin()->GetThemeColors();
	if(mpHeaderCard)     mpHeaderCard->SetBackGroundColor(tc.mCardSurface);
	if(mpHeaderAccent)   mpHeaderAccent->SetBackGroundColor(tc.mAccent);
	if(mpLblTitle)       mpLblTitle->SetDefaultFontColor(tc.mTextTitle);
	if(mpLblSummary)     mpLblSummary->SetDefaultFontColor(tc.mTextPrimary);
	if(mpDetailFrame)    mpDetailFrame->SetBackGroundColor(tc.mInputWell);
	if(mpLblDetailTitle) mpLblDetailTitle->SetDefaultFontColor(tc.mAccentBright);
	if(mpLblDetailBody)  mpLblDetailBody->SetDefaultFontColor(tc.mTextPrimary);
}

//--------------------------------------------------------------------

void cModelEditorWindowModelDoctor::RunScan()
{
	mvAllIssues.clear();
	mlErrorCount = 0;
	mlWarnCount = 0;

	cModelEditorWorld* pWorld = mpModelEditor ? (cModelEditorWorld*)mpModelEditor->GetEditorWorld() : NULL;
	if(pWorld == NULL)
	{
		PopulateTable();
		return;
	}

	auto AddIssue = [this](eModelDoctorSeverity aSev, const tString& asCat, const tString& asObj, int alEntID,
						   const tString& asSummary, const tString& asSuggestion)
	{
		sModelDoctorIssue iss;
		iss.mSeverity = aSev;
		iss.msCategory = asCat;
		iss.msObjectName = asObj;
		iss.mlEntityID = alEntID;
		iss.msSummary = asSummary;
		iss.msSuggestion = asSuggestion;
		mvAllIssues.push_back(iss);
		if(aSev == eModelDoctorSeverity_Error) ++mlErrorCount;
		else if(aSev == eModelDoctorSeverity_Warning) ++mlWarnCount;
	};

	// Gather class Type & SubType
	tString sTypeName, sSubTypeName;
	cEditorClassInstance* pClass = pWorld->GetClass();
	if(pClass && pClass->GetClass())
	{
		cEditorUserClassSubType* pSub = (cEditorUserClassSubType*)pClass->GetClass();
		sSubTypeName = pSub->GetName();
		if(pSub->GetParent()) sTypeName = pSub->GetParent()->GetName();
	}

	bool bDynamic = IsDynamicClass(sTypeName, sSubTypeName);
	bool bIsLamp = (LowerStr(sTypeName) == "lamp" || LowerStr(sSubTypeName) == "lamp");
	bool bIsStaticProp = (LowerStr(sTypeName) == "staticprop");

	// Collect entity groups
	std::vector<cEntityWrapperSubMesh*> vSubMeshes;
	std::vector<cEntityWrapperBody*> vBodies;
	std::vector<cEntityWrapperBodyShape*> vShapes;
	std::vector<iEntityWrapperJoint*> vJoints;
	int lLightOrBBCount = 0;

	tEntityWrapperMap& mapEnts = pWorld->GetEntities();
	for(tEntityWrapperMapIt it = mapEnts.begin(); it != mapEnts.end(); ++it)
	{
		iEntityWrapper* pEnt = it->second;
		if(pEnt == NULL) continue;
		switch(pEnt->GetTypeID())
		{
		case eEditorEntityType_SubMesh:   vSubMeshes.push_back((cEntityWrapperSubMesh*)pEnt); break;
		case eEditorEntityType_Body:      vBodies.push_back((cEntityWrapperBody*)pEnt); break;
		case eEditorEntityType_BodyShape: vShapes.push_back((cEntityWrapperBodyShape*)pEnt); break;
		case eEditorEntityType_Joint:     vJoints.push_back((iEntityWrapperJoint*)pEnt); break;
		case eEditorEntityType_Light:
		case eEditorEntityType_Billboard: ++lLightOrBBCount; break;
		default: break;
		}
	}

	// 1. Check mesh presence & world scale sanity
	if(vSubMeshes.empty())
	{
		AddIssue(eModelDoctorSeverity_Warning, "Mesh", "(Model)", -1,
				 "No SubMeshes loaded in this entity.",
				 "Use File -> Import Mesh to load a .dae or .fbx mesh for this entity.");
	}
	else
	{
		tEntityWrapperList lstSubs;
		for(size_t i = 0; i < vSubMeshes.size(); ++i) lstSubs.push_back(vSubMeshes[i]);
		cVector3f vMin, vMax;
		if(cEntityWrapperBodyShape::ComputeSubMeshesWorldBounds(lstSubs, vMin, vMax))
		{
			cVector3f vSz = vMax - vMin;
			float fMaxDim = cMath::Max(vSz.x, cMath::Max(vSz.y, vSz.z));
			if(fMaxDim < 0.02f)
			{
				AddIssue(eModelDoctorSeverity_Warning, "Scale", "(Mesh)", vSubMeshes[0]->GetID(),
						 "Model is extremely tiny (< 2 cm across).",
						 "Use SubMesh -> Mesh & Pivot Tools -> Target H (m) + Rescale to fix Blender export scale.");
			}
			else if(fMaxDim > 25.0f)
			{
				char szBuf[96];
				snprintf(szBuf, sizeof(szBuf), "Model is very large (%.1fm across) - possible export unit mismatch.", fMaxDim);
				AddIssue(eModelDoctorSeverity_Warning, "Scale", "(Mesh)", vSubMeshes[0]->GetID(),
						 szBuf,
						 "If exported from Blender/Maya in centimeters, rescale using SubMesh -> Mesh & Pivot Tools.");
			}
		}
	}

	// 2. Check SubMesh materials & Body attachment
	cFileSearcher* pFS = mpModelEditor->GetEngine()->GetResources()->GetFileSearcher();
	for(size_t i = 0; i < vSubMeshes.size(); ++i)
	{
		cEntityWrapperSubMesh* pSub = vSubMeshes[i];

		// Material path validity
		tString sMat = pSub->GetMaterialFile();
		if(!sMat.empty())
		{
			tWString sW = cString::To16Char(cString::ReplaceCharTo(sMat, "\\", "/"));
			bool bFound = cPlatform::FileExists(sW) ||
						  !pFS->GetFilePath(sMat).empty() ||
						  !pFS->GetFilePath(cString::GetFileName(sMat)).empty();
			if(!bFound)
			{
				AddIssue(eModelDoctorSeverity_Error, "Material", pSub->GetName(), pSub->GetID(),
						 "Material file not found: " + sMat,
						 "Select this SubMesh and pick a valid .mat file in the Material field.");
			}
		}

		// Attachment check for dynamic/moveable entities (skip bone-skinned submeshes)
		if(bDynamic && !vBodies.empty())
		{
			bool bAttachedToBodyOrBone = (pSub->GetParent() != NULL &&
				(pSub->GetParent()->GetTypeID() == eEditorEntityType_Body ||
				 pSub->GetParent()->GetTypeID() == eEditorEntityType_Bone));
			if(!bAttachedToBodyOrBone)
			{
				AddIssue(eModelDoctorSeverity_Error, "Attachment", pSub->GetName(), pSub->GetID(),
						 "SubMesh is not attached to any Body (visual mesh will stay frozen while physics moves!).",
						 "Attach this SubMesh to its physics Body (or click Auto-Fix Safe Issues if there is 1 Body).");
			}
		}
	}

	// 3. Check Bodies (shapes, material, mass)
	if(bDynamic && vBodies.empty() && !bIsStaticProp)
	{
		AddIssue(eModelDoctorSeverity_Error, "Physics", "(Model)", -1,
				 "Entity class '" + sTypeName + "/" + sSubTypeName + "' has no Physics Body.",
				 "Go to Shapes -> Smart Multi-Box (Auto) -> Fit + Create Body (with a Body Preset) to create one.");
	}

	std::set<tString> setBodyNames;
	for(size_t i = 0; i < vBodies.size(); ++i)
	{
		cEntityWrapperBody* pBody = vBodies[i];
		setBodyNames.insert(pBody->GetName());

		if(pBody->GetComponents().empty())
		{
			AddIssue(eModelDoctorSeverity_Error, "Physics", pBody->GetName(), pBody->GetID(),
					 "Body has 0 Collision Shapes attached (invisible to Newton physics).",
					 "Add at least one Box/Sphere/Cylinder/Capsule shape to this Body, or delete the empty Body.");
		}

		if(pBody->GetMaterial().empty())
		{
			AddIssue(eModelDoctorSeverity_Warning, "Physics", pBody->GetName(), pBody->GetID(),
					 "Body has no Physics Material assigned (impacts/footsteps may be silent).",
					 "Assign a surface material (e.g. Wood, Metal, Rock) in Body properties or click Auto-Fix.");
		}

		if(bDynamic && pBody->GetMass() <= 0.0001f && vBodies.size() == 1)
		{
			AddIssue(eModelDoctorSeverity_Warning, "Physics", pBody->GetName(), pBody->GetID(),
					 "Body Mass is 0 on a moveable entity class (object will be frozen static in-game).",
					 "Set Mass > 0 (e.g. 2-15 kg) in the Body tab, or click Auto-Fix Safe Issues.");
		}
	}

	// 4. Orphan BodyShapes not assigned to any Body
	for(size_t i = 0; i < vShapes.size(); ++i)
	{
		cEntityWrapperBodyShape* pShape = vShapes[i];
		if(pShape->GetParentBody() == NULL)
		{
			AddIssue(eModelDoctorSeverity_Warning, "Shape", pShape->GetName(), pShape->GetID(),
					 "Collision Shape is not part of any Body (it will NOT collide in-game!).",
					 "Select this shape (or all shapes) and click 'Create Body' in the Shape tab.");
		}
	}

	// 5. Joints check (required joint type + connected ChildBody)
	int lHingeCount = 0;
	int lSliderCount = 0;
	for(size_t i = 0; i < vJoints.size(); ++i)
	{
		iEntityWrapperJoint* pJ = vJoints[i];
		if(pJ->GetJointType() == eEditorEntityJointType_Hinge) ++lHingeCount;
		else if(pJ->GetJointType() == eEditorEntityJointType_Slider) ++lSliderCount;

		if(pJ->GetChildBody() == NULL)
		{
			AddIssue(eModelDoctorSeverity_Error, "Joint", pJ->GetName(), pJ->GetID(),
					 "Joint has no Child Body connected (joint will have no effect in-game).",
					 "Select this Joint and assign the moving Body as its Child Body.");
		}
	}

	if(NeedsHingeJoint(sTypeName, sSubTypeName) && lHingeCount == 0)
	{
		AddIssue(eModelDoctorSeverity_Error, "Joint", "(Model)", -1,
				 "Entity '" + sTypeName + "/" + sSubTypeName + "' requires a Hinge Joint, but none was found.",
				 "Place a Hinge Joint at the pivot axis and connect your moving Body as its Child Body.");
	}
	if(NeedsSliderJoint(sTypeName, sSubTypeName) && lSliderCount == 0)
	{
		AddIssue(eModelDoctorSeverity_Error, "Joint", "(Model)", -1,
				 "Entity '" + sTypeName + "/" + sSubTypeName + "' requires a Slider Joint, but none was found.",
				 "Place a Slider Joint along the travel axis and connect your moving Body as its Child Body.");
	}

	// 6. MainPhysicsBody variable check
	if(pClass)
	{
		cEditorVarInstance* pMainVar = pClass->GetVarInstance(_W("MainPhysicsBody"));
		if(pMainVar)
		{
			tString sMainName = cString::To8Char(pMainVar->GetValue());
			if(!sMainName.empty() && setBodyNames.count(sMainName) == 0)
			{
				AddIssue(eModelDoctorSeverity_Warning, "Variables", "MainPhysicsBody", -1,
						 "MainPhysicsBody points to '" + sMainName + "', which does not match any Body in this model.",
						 "Open Variables and set MainPhysicsBody to an existing Body name, or click Auto-Fix.");
			}
		}
	}

	// 7. Lamp without Light/Billboard check
	if(bIsLamp && lLightOrBBCount == 0)
	{
		AddIssue(eModelDoctorSeverity_Warning, "Lamp", "(Model)", -1,
				 "Lamp entity has no Point Light or Billboard attached.",
				 "Add a Point Light (and optional halo Billboard) so lighting this lamp illuminates the room.");
	}

	// 8. Animations check
	tAnimWrapperVec& vAnims = pWorld->GetAnimations();
	for(size_t i = 0; i < vAnims.size(); ++i)
	{
		cAnimationWrapper& anim = vAnims[i];
		tString sAName = anim.GetName().empty() ? "(unnamed)" : anim.GetName();
		if(anim.GetName().empty())
		{
			AddIssue(eModelDoctorSeverity_Error, "Animation", sAName, -1,
					 "Animation entry has an empty State Name.",
					 "Open Animations in the left sidebar and give this clip a valid state name.");
		}
		if(anim.GetFile().empty())
		{
			AddIssue(eModelDoctorSeverity_Error, "Animation", sAName, -1,
					 "Animation clip has no .dae_anim file assigned.",
					 "Open Animations in the left sidebar and browse to a .dae_anim file.");
		}
		else
		{
			tWString sW = cString::To16Char(cString::ReplaceCharTo(anim.GetFile(), "\\", "/"));
			bool bFound = cPlatform::FileExists(sW) ||
						  !pFS->GetFilePath(anim.GetFile()).empty() ||
						  !pFS->GetFilePath(cString::GetFileName(anim.GetFile())).empty();
			if(!bFound)
			{
				AddIssue(eModelDoctorSeverity_Error, "Animation", sAName, -1,
						 "Animation file not found: " + anim.GetFile(),
						 "Verify the .dae_anim file exists in your project/game directory.");
			}
		}
		if(!anim.IsValid() && !anim.GetName().empty() && !anim.GetFile().empty())
		{
			AddIssue(eModelDoctorSeverity_Error, "Animation", sAName, -1,
					 "Animation clip has an incomplete PlaySound event (missing sound value).",
					 "Open Animations -> Timed Animation Events and pick a .snt sound for each PlaySound event.");
		}
	}

	// Summary header text
	if(mpLblSummary)
	{
		tWString sClassTag = sTypeName.empty() ? _W("Unassigned Class") : cString::To16Char(sTypeName + " / " + sSubTypeName);
		if(mvAllIssues.empty())
		{
			mpLblSummary->SetText(_W("Class: ") + sClassTag + _W("  |  Healthy! Zero errors or warnings found."));
		}
		else
		{
			mpLblSummary->SetText(_W("Class: ") + sClassTag + _W("  |  Found ") +
								  cString::ToStringW(mlErrorCount) + _W(" error(s) and ") +
								  cString::ToStringW(mlWarnCount) + _W(" warning(s)."));
		}
	}

	if(mpBtnFilterAll)      mpBtnFilterAll->SetText(_W("All (") + cString::ToStringW((int)mvAllIssues.size()) + _W(")"));
	if(mpBtnFilterErrors)   mpBtnFilterErrors->SetText(_W("Errors (") + cString::ToStringW(mlErrorCount) + _W(")"));
	if(mpBtnFilterWarnings) mpBtnFilterWarnings->SetText(_W("Warnings (") + cString::ToStringW(mlWarnCount) + _W(")"));

	PopulateTable();
}

//--------------------------------------------------------------------

void cModelEditorWindowModelDoctor::PopulateTable()
{
	mvFilteredIndices.clear();
	if(mpLstIssues == NULL) return;
	mpLstIssues->ClearItems();

	for(size_t i = 0; i < mvAllIssues.size(); ++i)
	{
		const sModelDoctorIssue& iss = mvAllIssues[i];
		if(mlFilterMode == 1 && iss.mSeverity != eModelDoctorSeverity_Error) continue;
		if(mlFilterMode == 2 && iss.mSeverity != eModelDoctorSeverity_Warning) continue;

		mvFilteredIndices.push_back((int)i);
		cWidgetItem* pItem = mpLstIssues->AddItem();
		tWString sSev = (iss.mSeverity == eModelDoctorSeverity_Error) ? _W("[ERROR]") :
						(iss.mSeverity == eModelDoctorSeverity_Warning) ? _W("[WARN]") : _W("[INFO]");
		pItem->AddProperty(sSev);
		pItem->AddProperty(cString::To16Char(iss.msCategory));
		pItem->AddProperty(cString::To16Char(iss.msObjectName));
		pItem->AddProperty(cString::To16Char(iss.msSummary));
	}

	if(mvFilteredIndices.empty())
	{
		cWidgetItem* pItem = mpLstIssues->AddItem();
		pItem->AddProperty(_W("[OK]"));
		pItem->AddProperty(_W("Healthy"));
		pItem->AddProperty(_W("-"));
		pItem->AddProperty(mvAllIssues.empty() ? _W("No issues found - this entity looks ready for Amnesia!") : _W("No issues match this filter."));
	}

	UpdateDetailBox();
}

//--------------------------------------------------------------------

void cModelEditorWindowModelDoctor::UpdateDetailBox()
{
	if(mpLstIssues == NULL || mpLblDetailTitle == NULL || mpLblDetailBody == NULL)
		return;

	int lSel = mpLstIssues->GetSelectedItem();
	if(lSel < 0 || lSel >= (int)mvFilteredIndices.size())
	{
		mpLblDetailTitle->SetText(_W("Select an issue to inspect details"));
		mpLblDetailBody->SetText(_W("Double-click any issue row to select and focus the affected object in the viewport."));
		if(mpBtnSelectObj) mpBtnSelectObj->SetEnabled(false);
		return;
	}

	const sModelDoctorIssue& iss = mvAllIssues[mvFilteredIndices[lSel]];
	mpLblDetailTitle->SetText(cString::To16Char("[" + iss.msCategory + "] " + iss.msObjectName + " - " + iss.msSummary));
	mpLblDetailBody->SetText(_W("Fix: ") + cString::To16Char(iss.msSuggestion));
	if(mpBtnSelectObj) mpBtnSelectObj->SetEnabled(iss.mlEntityID >= 0);
}

//--------------------------------------------------------------------

void cModelEditorWindowModelDoctor::FocusSelectedIssue()
{
	if(mpLstIssues == NULL || mpModelEditor == NULL) return;
	int lSel = mpLstIssues->GetSelectedItem();
	if(lSel < 0 || lSel >= (int)mvFilteredIndices.size()) return;

	int lEntID = mvAllIssues[mvFilteredIndices[lSel]].mlEntityID;
	if(lEntID < 0) return;

	cEditorEditModeSelect* pSelMode = (cEditorEditModeSelect*)mpModelEditor->GetEditMode("Select");
	if(pSelMode == NULL) return;

	mpModelEditor->SetCurrentEditMode(pSelMode);
	iEntityWrapper* pEnt = mpModelEditor->GetEditorWorld()->GetEntity(lEntID);
	if(pEnt)
	{
		cEditorActionCompoundAction* pFocusAct = hplNew(cEditorActionCompoundAction, ("Model Doctor Select & Focus"));
		pFocusAct->AddAction(pSelMode->CreateSelectEntityAction(tIntList(1, lEntID), eSelectActionType_Select));
		mpModelEditor->AddAction(pFocusAct);
		if(cEditorWindowViewport* pVP = mpModelEditor->GetFocusedViewport())
			pVP->FocusOnSelection(mpModelEditor->GetSelection());
		mpModelEditor->SetLayoutNeedsUpdate(true);
	}
	SetActive(false);
}

//--------------------------------------------------------------------

void cModelEditorWindowModelDoctor::RunAutoFixes()
{
	cModelEditorWorld* pWorld = mpModelEditor ? (cModelEditorWorld*)mpModelEditor->GetEditorWorld() : NULL;
	if(pWorld == NULL) return;

	tString sTypeName, sSubTypeName;
	cEditorClassInstance* pClass = pWorld->GetClass();
	if(pClass && pClass->GetClass())
	{
		cEditorUserClassSubType* pSub = (cEditorUserClassSubType*)pClass->GetClass();
		sSubTypeName = pSub->GetName();
		if(pSub->GetParent()) sTypeName = pSub->GetParent()->GetName();
	}
	bool bDynamic = IsDynamicClass(sTypeName, sSubTypeName);

	std::vector<cEntityWrapperSubMesh*> vSubMeshes;
	std::vector<cEntityWrapperBody*> vBodies;
	tEntityWrapperMap& mapEnts = pWorld->GetEntities();
	for(tEntityWrapperMapIt it = mapEnts.begin(); it != mapEnts.end(); ++it)
	{
		iEntityWrapper* pEnt = it->second;
		if(pEnt == NULL) continue;
		if(pEnt->GetTypeID() == eEditorEntityType_SubMesh) vSubMeshes.push_back((cEntityWrapperSubMesh*)pEnt);
		else if(pEnt->GetTypeID() == eEditorEntityType_Body) vBodies.push_back((cEntityWrapperBody*)pEnt);
	}

	cEditorActionCompoundAction* pComp = hplNew(cEditorActionCompoundAction, ("Model Doctor Auto-Fix"));
	int lFixed = 0;

	// 1. Default physics material + sensible dynamic mass (Undo-able!)
	tString sDefMat = cEntityWrapperBodyShape::ResolveBestPhysicsMaterial(pWorld, "Default", "Wood");
	if(sDefMat.empty()) sDefMat = "Default";
	for(size_t i = 0; i < vBodies.size(); ++i)
	{
		cEntityWrapperBody* pBody = vBodies[i];
		if(pBody->GetMaterial().empty())
		{
			pComp->AddAction(pBody->CreateSetPropertyActionString(eBodyStr_Material, sDefMat));
			++lFixed;
		}
		if(bDynamic && vBodies.size() == 1 && pBody->GetMass() <= 0.0001f)
		{
			float fDefMass = (LowerStr(sTypeName) == "item" || LowerStr(sSubTypeName) == "grab") ? 2.5f : 10.0f;
			pComp->AddAction(pBody->CreateSetPropertyActionFloat(eBodyFloat_Mass, fDefMass));
			++lFixed;
		}
	}

	// 2. Attach unattached non-skinned SubMeshes when there is a single Body on a dynamic entity (Undo-able!)
	if(bDynamic && vBodies.size() == 1)
	{
		cEntityWrapperBody* pOnlyBody = vBodies[0];
		tIntList lstAttachIDs;
		const tEntityWrapperList& lstExisting = pOnlyBody->GetChildren();
		for(tEntityWrapperList::const_iterator cit = lstExisting.begin(); cit != lstExisting.end(); ++cit)
			if(*cit) lstAttachIDs.push_back((*cit)->GetID());
		bool bAddedSub = false;
		for(size_t i = 0; i < vSubMeshes.size(); ++i)
		{
			cEntityWrapperSubMesh* pSub = vSubMeshes[i];
			if(pSub->GetParent() == NULL ||
			   (pSub->GetParent()->GetTypeID() != eEditorEntityType_Body &&
			    pSub->GetParent()->GetTypeID() != eEditorEntityType_Bone))
			{
				lstAttachIDs.push_back(pSub->GetID());
				bAddedSub = true;
				++lFixed;
			}
		}
		if(bAddedSub)
			pComp->AddAction(hplNew(cEditorActionEntityAttachChildren, (pWorld, pOnlyBody->GetID(), lstAttachIDs)));
	}

	if(!pComp->IsEmpty())
		mpModelEditor->AddAction(pComp);
	else
		hplDelete(pComp);

	// 3. Fix broken MainPhysicsBody variable if a valid Body exists
	if(pClass && !vBodies.empty())
	{
		cEditorVarInstance* pMainVar = pClass->GetVarInstance(_W("MainPhysicsBody"));
		if(pMainVar)
		{
			tString sCur = cString::To8Char(pMainVar->GetValue());
			if(!sCur.empty())
			{
				bool bFound = false;
				for(size_t i = 0; i < vBodies.size(); ++i)
					if(vBodies[i]->GetName() == sCur) { bFound = true; break; }
				if(!bFound)
				{
					pMainVar->SetValue(cString::To16Char(vBodies[0]->GetName()));
					pWorld->IncModifications();
					++lFixed;
				}
			}
		}
	}

	if(lFixed > 0)
		mpModelEditor->SetLayoutNeedsUpdate(true);

	RunScan();
}

//--------------------------------------------------------------------

bool cModelEditorWindowModelDoctor::FilterBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == mpBtnFilterAll)           mlFilterMode = 0;
	else if(apWidget == mpBtnFilterErrors)   mlFilterMode = 1;
	else if(apWidget == mpBtnFilterWarnings) mlFilterMode = 2;

	if(mpBtnFilterAll)      mpBtnFilterAll->SetPressed(mlFilterMode == 0, false);
	if(mpBtnFilterErrors)   mpBtnFilterErrors->SetPressed(mlFilterMode == 1, false);
	if(mpBtnFilterWarnings) mpBtnFilterWarnings->SetPressed(mlFilterMode == 2, false);

	PopulateTable();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cModelEditorWindowModelDoctor, FilterBtn_Pressed);

//--------------------------------------------------------------------

bool cModelEditorWindowModelDoctor::List_SelectionChange(iWidget* apWidget, const cGuiMessageData& aData)
{
	UpdateDetailBox();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cModelEditorWindowModelDoctor, List_SelectionChange);

//--------------------------------------------------------------------

bool cModelEditorWindowModelDoctor::List_DoubleClick(iWidget* apWidget, const cGuiMessageData& aData)
{
	FocusSelectedIssue();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cModelEditorWindowModelDoctor, List_DoubleClick);

//--------------------------------------------------------------------

bool cModelEditorWindowModelDoctor::ActionBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == mpBtnRescan)
		RunScan();
	else if(apWidget == mpBtnSelectObj)
		FocusSelectedIssue();
	else if(apWidget == mpBtnAutoFix)
		RunAutoFixes();
	else if(apWidget == mpBtnClose)
		SetActive(false);

	return true;
}
kGuiCallbackDeclaredFuncEnd(cModelEditorWindowModelDoctor, ActionBtn_Pressed);

//--------------------------------------------------------------------
