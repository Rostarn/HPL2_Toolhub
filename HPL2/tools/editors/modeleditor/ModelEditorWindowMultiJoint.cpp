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

#include "ModelEditorWindowMultiJoint.h"
#include "ModelEditor.h"
#include "ModelEditorWorld.h"

#include "../common/EntityWrapper.h"
#include "../common/EntityWrapperBody.h"
#include "../common/EntityWrapperBodyShape.h"
#include "../common/EntityWrapperJoint.h"
#include "../common/EntityWrapperSubMesh.h"
#include "../common/EditorUserClassDefinitionManager.h"
#include "../common/EditorVar.h"

#include "impl/MeshLoaderMSH.h"
#include "graphics/Mesh.h"
#include "graphics/SubMesh.h"
#include "scene/Node3D.h"

#include <algorithm>
#include <map>

//--------------------------------------------------------------------

static const char* GetJointTypeNameStr(eEditorEntityJointType aType)
{
	switch(aType)
	{
	case eEditorEntityJointType_Slider:	return "Slider";
	case eEditorEntityJointType_Hinge:	return "Hinge";
	case eEditorEntityJointType_Screw:	return "Screw";
	case eEditorEntityJointType_Ball:	return "Ball";
	default:							return "Joint";
	}
}

static const char* GetJointTypeDefaultSuffix(eEditorEntityJointType aType)
{
	switch(aType)
	{
	case eEditorEntityJointType_Slider:	return "_slide";
	case eEditorEntityJointType_Hinge:	return "_hinge";
	case eEditorEntityJointType_Screw:	return "_screw";
	case eEditorEntityJointType_Ball:	return "_ball";
	default:							return "_part";
	}
}

static void CollectChildrenRecursive(iEntityWrapper* apEnt,
									 std::set<int>& asetVisited,
									 std::set<int>& asetSubMeshIDs,
									 std::set<tString>& asetSubMeshNames,
									 std::set<int>& asetAuxIDs)
{
	if(apEnt == NULL)
		return;

	tEntityWrapperList& lstChildren = apEnt->GetChildren();
	for(tEntityWrapperListIt it = lstChildren.begin(); it != lstChildren.end(); ++it)
	{
		iEntityWrapper* pChild = *it;
		if(pChild == NULL) continue;
		if(asetVisited.count(pChild->GetID())) continue;
		asetVisited.insert(pChild->GetID());

		int lType = pChild->GetTypeID();
		if(lType == eEditorEntityType_SubMesh)
		{
			asetSubMeshIDs.insert(pChild->GetID());
			asetSubMeshNames.insert(pChild->GetName());
		}
		else if(lType == eEditorEntityType_Light ||
				lType == eEditorEntityType_Billboard ||
				lType == eEditorEntityType_ParticleSystem ||
				lType == eEditorEntityType_Sound)
		{
			asetAuxIDs.insert(pChild->GetID());
		}

		CollectChildrenRecursive(pChild, asetVisited, asetSubMeshIDs, asetSubMeshNames, asetAuxIDs);
	}
}

static tWString TrimW(const tWString& asIn)
{
	size_t a = 0;
	while(a < asIn.size() && (asIn[a] == _W(' ') || asIn[a] == _W('\t'))) ++a;
	size_t b = asIn.size();
	while(b > a && (asIn[b - 1] == _W(' ') || asIn[b - 1] == _W('\t'))) --b;
	return asIn.substr(a, b - a);
}

//--------------------------------------------------------------------

cModelEditorWindowMultiJoint::cModelEditorWindowMultiJoint(cModelEditor* apEditor)
	: iEditorWindowPopUp(apEditor, "Multi-Joint Export Window", true, true, true, cVector2f(580, 480))
{
	mpModelEditor = apEditor;

	mpLabelStatus = NULL;
	mpGroupParts = NULL;
	mpLabelColJoint = NULL;
	mpLabelColSuffix = NULL;
	mpLabelColType = NULL;
	for(int i = 0; i < 4; ++i)
	{
		mvRowLabelJoint[i] = NULL;
		mvRowInputSuffix[i] = NULL;
		mvRowComboType[i] = NULL;
	}
	mpLabelPrimary = NULL;
	mpComboPrimary = NULL;
	mpGroupOutput = NULL;
	mpLabelBaseName = NULL;
	mpInputBaseName = NULL;
	mpLabelOutDir = NULL;
	mpInputOutDir = NULL;
	mpButtonBrowseDir = NULL;
	mpCheckCompound = NULL;
	mpButtonExport = NULL;
	mpButtonGrabPreset = NULL;
	mpButtonClose = NULL;
}

cModelEditorWindowMultiJoint::~cModelEditorWindowMultiJoint()
{
}

//--------------------------------------------------------------------

void cModelEditorWindowMultiJoint::OnInitLayout()
{
	iEditorWindowPopUp::OnInitLayout();
	mpWindow->SetText(_W("Multi-Joint Model Splitter & Compound Packager"));

	// Top status summary banner
	mpLabelStatus = mpSet->CreateWidgetLabel(cVector3f(18, 34, 0.1f), cVector2f(544, 34), _W(""), mpWindow);
	mpLabelStatus->SetWordWrap(true);
	mpLabelStatus->SetDefaultFontSize(12.0f);

	// Joint Groups Breakdown
	mpGroupParts = mpSet->CreateWidgetGroup(cVector3f(16, 74, 0.1f), cVector2f(548, 198), _W("Detected Joint Groups -> Vanilla Amnesia Entities"), mpWindow);

	mpLabelColJoint = mpSet->CreateWidgetLabel(cVector3f(12, 16, 0.1f), cVector2f(210, 18), _W("Joint Type & Count"), mpGroupParts);
	mpLabelColJoint->SetDefaultFontSize(11.0f);

	mpLabelColSuffix = mpSet->CreateWidgetLabel(cVector3f(228, 16, 0.1f), cVector2f(95, 18), _W("File Suffix"), mpGroupParts);
	mpLabelColSuffix->SetDefaultFontSize(11.0f);

	mpLabelColType = mpSet->CreateWidgetLabel(cVector3f(332, 16, 0.1f), cVector2f(204, 18), _W("Target Entity Type"), mpGroupParts);
	mpLabelColType->SetDefaultFontSize(11.0f);

	for(int i = 0; i < 4; ++i)
	{
		float fY = 38.0f + i * 31.0f;

		mvRowLabelJoint[i] = mpSet->CreateWidgetLabel(cVector3f(12, fY + 4.0f, 0.1f), cVector2f(210, 22), _W(""), mpGroupParts);
		mvRowLabelJoint[i]->SetDefaultFontSize(12.0f);
		mvRowLabelJoint[i]->SetVisible(false);

		mvRowInputSuffix[i] = mpSet->CreateWidgetTextBox(cVector3f(228, fY, 0.1f), cVector2f(94, 24), _W(""), mpGroupParts);
		mvRowInputSuffix[i]->SetDefaultFontSize(11.5f);
		mvRowInputSuffix[i]->SetVisible(false);

		mvRowComboType[i] = mpSet->CreateWidgetComboBox(cVector3f(332, fY, 0.1f), cVector2f(204, 24), _W(""), mpGroupParts);
		mvRowComboType[i]->SetCanEdit(false);
		mvRowComboType[i]->SetVisible(false);
	}

	mpLabelPrimary = mpSet->CreateWidgetLabel(cVector3f(12, 166, 0.1f), cVector2f(210, 22), _W("Static Frame / Base Owner:"), mpGroupParts);
	mpLabelPrimary->SetDefaultFontSize(11.5f);

	mpComboPrimary = mpSet->CreateWidgetComboBox(cVector3f(228, 163, 0.1f), cVector2f(308, 24), _W(""), mpGroupParts);
	mpComboPrimary->SetCanEdit(false);
	mpComboPrimary->SetToolTipEnabled(true);
	mpComboPrimary->SetToolTip(_W("This split entity keeps the static frame body and unattached submeshes. Other parts anchor their joints to World automatically."));

	// Output & Compound Settings
	mpGroupOutput = mpSet->CreateWidgetGroup(cVector3f(16, 282, 0.1f), cVector2f(548, 126), _W("Output & Level Editor Compound"), mpWindow);

	mpLabelBaseName = mpSet->CreateWidgetLabel(cVector3f(12, 20, 0.1f), cVector2f(104, 22), _W("Base Name:"), mpGroupOutput);
	mpLabelBaseName->SetDefaultFontSize(11.5f);

	mpInputBaseName = mpSet->CreateWidgetTextBox(cVector3f(118, 17, 0.1f), cVector2f(418, 24), _W(""), mpGroupOutput);
	mpInputBaseName->SetDefaultFontSize(11.5f);

	mpLabelOutDir = mpSet->CreateWidgetLabel(cVector3f(12, 54, 0.1f), cVector2f(104, 22), _W("Output Folder:"), mpGroupOutput);
	mpLabelOutDir->SetDefaultFontSize(11.5f);

	mpInputOutDir = mpSet->CreateWidgetTextBox(cVector3f(118, 51, 0.1f), cVector2f(378, 24), _W(""), mpGroupOutput);
	mpInputOutDir->SetDefaultFontSize(11.0f);

	mpButtonBrowseDir = mpSet->CreateWidgetButton(cVector3f(500, 51, 0.1f), cVector2f(36, 24), _W("..."), mpGroupOutput);
	mpButtonBrowseDir->SetToolTipEnabled(true);
	mpButtonBrowseDir->SetToolTip(_W("Choose output folder (picks folder of chosen file)"));
	mpButtonBrowseDir->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	mpCheckCompound = mpSet->CreateWidgetCheckBox(cVector3f(12, 88, 0.1f), cVector2f(524, 24),
												  _W("Package as Level Editor Compound (.expobj in [Compounds] library)"), mpGroupOutput);
	mpCheckCompound->SetChecked(true);
	mpCheckCompound->SetToolTipEnabled(true);
	mpCheckCompound->SetToolTip(_W("Creates a ready-to-place Compound containing all split entities aligned at (0,0,0) in Level Editor's Entities -> [Compounds] tab."));

	// Bottom Action Buttons
	mpButtonExport = mpSet->CreateWidgetButton(cVector3f(16, 424, 0.1f), cVector2f(236, 32), _W("Export Split Entities + Compound"), mpWindow);
	mpButtonExport->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	mpButtonGrabPreset = mpSet->CreateWidgetButton(cVector3f(262, 424, 0.1f), cVector2f(202, 32), _W("Single-Entity Grab Preset"), mpWindow);
	mpButtonGrabPreset->SetToolTipEnabled(true);
	mpButtonGrabPreset->SetToolTip(_W("Alternative: keep as ONE .ent file using Object/Grab (allows pulling mixed drawers + non-locking doors in vanilla Amnesia)."));
	mpButtonGrabPreset->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	mpButtonClose = mpSet->CreateWidgetButton(cVector3f(474, 424, 0.1f), cVector2f(90, 32), _W("Close"), mpWindow);
	mpButtonClose->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));
}

//--------------------------------------------------------------------

void cModelEditorWindowMultiJoint::OnSetActive(bool abX)
{
	iEditorWindowPopUp::OnSetActive(abX);

	if(abX)
	{
		AnalyzeCurrentModel();
		RefreshUI();
	}
}

//--------------------------------------------------------------------

void cModelEditorWindowMultiJoint::AnalyzeCurrentModel()
{
	mvGroups.clear();

	cModelEditorWorld* pWorld = (cModelEditorWorld*)mpModelEditor->GetEditorWorld();
	if(pWorld == NULL)
		return;

	// Group joints by eEditorEntityJointType (ordered nicely: Slider, Hinge, Screw, Ball)
	std::map<eEditorEntityJointType, sJointGroupInfo> mapGroups;
	tEntityWrapperMap& mapEnts = pWorld->GetEntities();

	for(tEntityWrapperMapIt it = mapEnts.begin(); it != mapEnts.end(); ++it)
	{
		iEntityWrapper* pEnt = it->second;
		if(pEnt == NULL || pEnt->GetTypeID() != eEditorEntityType_Joint)
			continue;

		iEntityWrapperJoint* pJoint = (iEntityWrapperJoint*)pEnt;
		eEditorEntityJointType jType = (eEditorEntityJointType)((iEntityWrapperTypeJoint*)pJoint->GetType())->GetJointType();

		sJointGroupInfo& grp = mapGroups[jType];
		if(grp.mvJoints.empty())
		{
			grp.mJointType = jType;
			grp.msGroupLabel = GetJointTypeNameStr(jType);
			grp.msDefaultSuffix = GetJointTypeDefaultSuffix(jType);
		}
		grp.mvJoints.push_back(pJoint);

		// Child body always belongs to this joint's group
		cEntityWrapperBody* pChildBody = pJoint->GetChildBody();
		if(pChildBody)
			grp.msetBodyIDs.insert(pChildBody->GetID());

		// Dynamic parent body (if not static mass==0 frame) also belongs to this joint's group
		cEntityWrapperBody* pParentBody = pJoint->GetParentBody();
		if(pParentBody && pParentBody->GetMass() > 0.0001f)
			grp.msetBodyIDs.insert(pParentBody->GetID());
	}

	const eEditorEntityJointType vOrder[4] = {
		eEditorEntityJointType_Slider,
		eEditorEntityJointType_Hinge,
		eEditorEntityJointType_Screw,
		eEditorEntityJointType_Ball
	};

	for(int k = 0; k < 4; ++k)
	{
		std::map<eEditorEntityJointType, sJointGroupInfo>::iterator it = mapGroups.find(vOrder[k]);
		if(it != mapGroups.end() && it->second.mvJoints.empty() == false)
			mvGroups.push_back(it->second);
	}
}

//--------------------------------------------------------------------

void cModelEditorWindowMultiJoint::PopulateTypeOptionsForRow(int alRow, eEditorEntityJointType aJointType)
{
	if(alRow < 0 || alRow >= 4 || mvRowComboType[alRow] == NULL)
		return;

	mvRowComboType[alRow]->ClearItems();
	mvRowTypeOptions[alRow].clear();

	cEditorUserClassDefinition* pDef = mpModelEditor->GetClassDefinitionManager()->GetDefinition(eUserClassDefinition_Entity);
	if(pDef == NULL)
		return;

	// Preferred default type/subtype per joint type
	tString sDefType = "Object";
	tString sDefSubType = "Grab";
	if(aJointType == eEditorEntityJointType_Slider) { sDefType = "Object"; sDefSubType = "Slide"; }
	else if(aJointType == eEditorEntityJointType_Hinge) { sDefType = "SwingDoor"; sDefSubType = ""; }
	else if(aJointType == eEditorEntityJointType_Screw) { sDefType = "Wheel"; sDefSubType = ""; }
	else if(aJointType == eEditorEntityJointType_Ball) { sDefType = "Object"; sDefSubType = "Grab"; }

	// Populate curated top choices first, then all remaining entity types from EntityTypes.cfg
	struct sPref { const char* Type; const char* Sub; };
	const sPref vCurated[] = {
		{ "Object", "Slide" },
		{ "SwingDoor", "" },
		{ "Wheel", "" },
		{ "Lever", "" },
		{ "MultiSlider", "" },
		{ "Chest", "" },
		{ "Object", "Grab" },
		{ "Object", "Push" },
		{ "Object", "Static" }
	};

	std::set<tString> setAdded;
	int lDefaultIdx = 0;

	for(int i = 0; i < (int)(sizeof(vCurated)/sizeof(vCurated[0])); ++i)
	{
		cEditorUserClassType* pType = pDef->GetType(vCurated[i].Type);
		if(pType == NULL) continue;
		cEditorUserClassSubType* pSub = pType->GetSubType(vCurated[i].Sub);
		if(pSub == NULL && tString(vCurated[i].Sub).empty() && pType->GetSubTypeNum() > 0)
			pSub = pType->GetSubType(0);
		if(pSub == NULL) continue;

		tString sKey = pType->GetName() + "::" + pSub->GetName();
		if(setAdded.count(sKey)) continue;
		setAdded.insert(sKey);

		sEntityTypeOption opt;
		opt.msType = pType->GetName();
		opt.msSubType = pSub->GetName();
		opt.msDisplay = cString::To16Char(opt.msType + (opt.msSubType.empty() ? "" : (" / " + opt.msSubType)));

		if(opt.msType == sDefType && (opt.msSubType == sDefSubType || (sDefSubType.empty() && opt.msSubType.empty())))
			lDefaultIdx = (int)mvRowTypeOptions[alRow].size();

		mvRowTypeOptions[alRow].push_back(opt);
		mvRowComboType[alRow]->AddItem(opt.msDisplay);
	}

	if(mvRowComboType[alRow]->GetItemNum() > 0)
		mvRowComboType[alRow]->SetSelectedItem(lDefaultIdx, false, false);
}

//--------------------------------------------------------------------

void cModelEditorWindowMultiJoint::RefreshUI()
{
	cModelEditorWorld* pWorld = (cModelEditorWorld*)mpModelEditor->GetEditorWorld();

	int lTotalJoints = 0;
	for(size_t i = 0; i < mvGroups.size(); ++i)
		lTotalJoints += (int)mvGroups[i].mvJoints.size();

	if(mvGroups.size() >= 2)
	{
		mpLabelStatus->SetText(
			_W("Detected ") + cString::ToStringW((int)mvGroups.size()) +
			_W(" different joint types (") + cString::ToStringW(lTotalJoints) +
			_W(" joints total). Ready to auto-split into vanilla-compatible Amnesia entities + a 1-click Level Editor Compound!"));
	}
	else if(mvGroups.size() == 1)
	{
		mpLabelStatus->SetText(
			_W("Detected 1 joint type (") + cString::To16Char(mvGroups[0].msGroupLabel) + _W(", ") +
			cString::ToStringW(lTotalJoints) +
			_W(" joints). A single entity already works natively in Amnesia, or you can still export below."));
	}
	else
	{
		mpLabelStatus->SetText(
			_W("No joints detected in this model yet. Create bodies and joints (Slider, Hinge, Screw, Ball), then open this tool to split & package them."));
	}

	mpComboPrimary->ClearItems();
	int lBestPrimary = 0;
	int lBestJointCount = -1;

	for(int i = 0; i < 4; ++i)
	{
		bool bShow = (i < (int)mvGroups.size());
		mvRowLabelJoint[i]->SetVisible(bShow);
		mvRowInputSuffix[i]->SetVisible(bShow);
		mvRowComboType[i]->SetVisible(bShow);

		if(bShow)
		{
			const sJointGroupInfo& grp = mvGroups[i];
			tWString sRowDesc = cString::To16Char(grp.msGroupLabel) + _W(" (") +
								cString::ToStringW((int)grp.mvJoints.size()) + _W(" joint") +
								(grp.mvJoints.size() == 1 ? _W("") : _W("s")) + _W(", ") +
								cString::ToStringW((int)grp.msetBodyIDs.size()) + _W(" bod") +
								(grp.msetBodyIDs.size() == 1 ? _W("y)") : _W("ies)"));

			mvRowLabelJoint[i]->SetText(sRowDesc);
			mvRowInputSuffix[i]->SetText(cString::To16Char(grp.msDefaultSuffix));
			PopulateTypeOptionsForRow(i, grp.mJointType);

			mpComboPrimary->AddItem(cString::To16Char(grp.msGroupLabel + " (" + grp.msDefaultSuffix + ")"));
			if((int)grp.mvJoints.size() > lBestJointCount)
			{
				lBestJointCount = (int)grp.mvJoints.size();
				lBestPrimary = i;
			}
		}
	}

	if(mpComboPrimary->GetItemNum() > 0)
		mpComboPrimary->SetSelectedItem(lBestPrimary, false, false);

	// Default Base Name & Output Folder from current .ent or imported mesh path
	tWString sCurSave = mpModelEditor->GetSaveFilename();
	tWString sMeshFile = pWorld ? cString::To16Char(pWorld->GetMeshFilename()) : _W("");
	tWString sRefPath = sCurSave.empty() ? sMeshFile : sCurSave;

	tWString sBaseName = _W("multi_joint_model");
	tWString sOutDir = cString::AddSlashAtEndW(mpModelEditor->GetWorkingDir()) + _W("entities");

	if(sRefPath.empty() == false)
	{
		tWString sFile = cString::GetFileNameW(sRefPath);
		if(sFile.empty() == false)
			sBaseName = cString::SetFileExtW(sFile, _W(""));

		tWString sDir = cString::GetFilePathW(sRefPath);
		if(sDir.empty() == false)
			sOutDir = sDir;
	}

	mpInputBaseName->SetText(sBaseName);
	mpInputOutDir->SetText(sOutDir);
	msSelectedOutDir = sOutDir;

	bool bCanExport = (mvGroups.empty() == false && pWorld && pWorld->GetMesh() != NULL);
	mpButtonExport->SetEnabled(bCanExport);
	mpButtonGrabPreset->SetEnabled(pWorld && pWorld->GetMesh() != NULL);
}

//--------------------------------------------------------------------

bool cModelEditorWindowMultiJoint::SaveSubMeshSubsetToMSH(cMesh* apSrcMesh,
														  const std::set<tString>& asetSubMeshNames,
														  const tWString& asOutMshPath)
{
	if(apSrcMesh == NULL || asetSubMeshNames.empty())
		return false;

	cResources* pRes = mpModelEditor->GetEngine()->GetResources();
	cGraphics* pGfx = mpModelEditor->GetEngine()->GetGraphics();

	cMesh* pTempMesh = hplNew(cMesh, ("TempMultiJointSplit", asOutMshPath,
									  pRes->GetMaterialManager(),
									  pRes->GetAnimationManager()));

	for(int i = 0; i < apSrcMesh->GetSubMeshNum(); ++i)
	{
		cSubMesh* pSrcSub = apSrcMesh->GetSubMesh(i);
		if(pSrcSub == NULL) continue;
		if(asetSubMeshNames.count(pSrcSub->GetName()) == 0)
			continue;

		cSubMesh* pNewSub = pTempMesh->CreateSubMesh(pSrcSub->GetName());
		pNewSub->SetMaterialName(pSrcSub->GetMaterialName());
		pNewSub->SetLocalTransform(pSrcSub->GetLocalTransform());
		pNewSub->SetModelScale(pSrcSub->GetModelScale());
		pNewSub->SetIsCollideShape(pSrcSub->IsCollideShape());
		pNewSub->SetDoubleSided(pSrcSub->GetDoubleSided());

		// Copy colliders if any
		for(int c = 0; c < pSrcSub->GetColliderNum(); ++c)
		{
			cMeshCollider* pSrcCol = pSrcSub->GetCollider(c);
			cMeshCollider* pNewCol = pNewSub->CreateCollider(pSrcCol->mType);
			pNewCol->m_mtxOffset = pSrcCol->m_mtxOffset;
			pNewCol->mvSize = pSrcCol->mvSize;
			pNewCol->mbCharCollider = pSrcCol->mbCharCollider;
		}

		// Borrow vertex buffer pointer for serialization (cleared before deletion!)
		pNewSub->SetVertexBuffer(pSrcSub->GetVertexBuffer());

		// Copy matching scene node transform if present
		cNode3D* pSrcNode = apSrcMesh->GetNodeByName(pSrcSub->GetName());
		if(pSrcNode)
		{
			cNode3D* pNewNode = pTempMesh->GetRootNode()->CreateChild(pSrcNode->GetName());
			pNewNode->SetMatrix(pSrcNode->GetLocalMatrix());
		}
	}

	cMeshLoaderMSH mshLoader(pGfx->GetLowLevel());
	bool bSaved = mshLoader.SaveMesh(pTempMesh, asOutMshPath);

	// Detach borrowed vertex buffers so ~cSubMesh() does not destroy the source mesh's buffers!
	for(int i = 0; i < pTempMesh->GetSubMeshNum(); ++i)
	{
		cSubMesh* pNewSub = pTempMesh->GetSubMesh(i);
		if(pNewSub) pNewSub->SetVertexBuffer(NULL);
	}

	hplDelete(pTempMesh);
	return bSaved;
}

//--------------------------------------------------------------------

bool cModelEditorWindowMultiJoint::ExportSplitPart(cModelEditorWorld* apWorld,
												   const sJointGroupInfo& aGroup,
												   const tString& asTypeName,
												   const tString& asSubTypeName,
												   const tWString& asOutEntPath,
												   const tWString& asOutMshPath)
{
	if(apWorld == NULL || apWorld->GetMesh() == NULL)
		return false;

	cMesh* pSrcMesh = apWorld->GetMesh()->GetMesh();
	if(pSrcMesh == NULL)
		return false;

	// 1. Save standalone .msh containing ONLY this part's submeshes
	if(SaveSubMeshSubsetToMSH(pSrcMesh, aGroup.msetSubMeshNames, asOutMshPath) == false)
		return false;

	// Build submesh name -> sequential SubMeshID map matching the new .msh order
	std::map<tString, int> mapNewSubMeshID;
	int lNewSubIdx = 0;
	for(int i = 0; i < pSrcMesh->GetSubMeshNum(); ++i)
	{
		cSubMesh* pSrcSub = pSrcMesh->GetSubMesh(i);
		if(pSrcSub && aGroup.msetSubMeshNames.count(pSrcSub->GetName()))
			mapNewSubMeshID[pSrcSub->GetName()] = lNewSubIdx++;
	}

	// Build set of all entity IDs present in this split .ent (for pruning dangling <Child ID="..."/>)
	std::set<int> setAllowedIDs;
	setAllowedIDs.insert(aGroup.msetBodyIDs.begin(), aGroup.msetBodyIDs.end());
	setAllowedIDs.insert(aGroup.msetShapeIDs.begin(), aGroup.msetShapeIDs.end());
	setAllowedIDs.insert(aGroup.msetSubMeshIDs.begin(), aGroup.msetSubMeshIDs.end());
	setAllowedIDs.insert(aGroup.msetAuxEntityIDs.begin(), aGroup.msetAuxEntityIDs.end());
	for(size_t i = 0; i < aGroup.mvJoints.size(); ++i)
		setAllowedIDs.insert(aGroup.mvJoints[i]->GetID());

	// 2. Build .ent XML document matching cModelEditorWorld::Save format exactly
	iXmlDocument* pDoc = mpModelEditor->GetEngine()->GetResources()->GetLowLevel()->CreateXmlDocument();
	pDoc->SetValue("Entity");

	cXmlElement* pModelData = pDoc->CreateChildElement("ModelData");
	cXmlElement* pEntitiesElem = pModelData->CreateChildElement("Entities");
	cXmlElement* pMeshElem = pModelData->CreateChildElement("Mesh");
	cXmlElement* pBonesElem = pModelData->CreateChildElement("Bones");
	cXmlElement* pShapesElem = pModelData->CreateChildElement("Shapes");
	cXmlElement* pBodiesElem = pModelData->CreateChildElement("Bodies");
	cXmlElement* pJointsElem = pModelData->CreateChildElement("Joints");
	pModelData->CreateChildElement("Animations");
	(void)pBonesElem;

	tString sRelMsh = cString::To8Char(mpModelEditor->GetPathRelToWD(asOutMshPath));
	if(sRelMsh.empty())
		sRelMsh = cString::To8Char(cString::GetFileNameW(asOutMshPath));
	pMeshElem->SetAttributeString("Filename", sRelMsh);

	// Save SubMeshes belonging to this part
	tEntityWrapperMap& mapEnts = apWorld->GetEntities();
	for(tEntityWrapperMapIt it = mapEnts.begin(); it != mapEnts.end(); ++it)
	{
		iEntityWrapper* pEnt = it->second;
		if(pEnt == NULL) continue;

		if(pEnt->GetTypeID() == eEditorEntityType_SubMesh && aGroup.msetSubMeshIDs.count(pEnt->GetID()))
		{
			pEnt->Save(pMeshElem);
		}
		else if(pEnt->GetTypeID() == eEditorEntityType_BodyShape && aGroup.msetShapeIDs.count(pEnt->GetID()))
		{
			pEnt->Save(pShapesElem);
		}
		else if(pEnt->GetTypeID() == eEditorEntityType_Body && aGroup.msetBodyIDs.count(pEnt->GetID()))
		{
			pEnt->Save(pBodiesElem);
		}
		else if(aGroup.msetAuxEntityIDs.count(pEnt->GetID()))
		{
			pEnt->Save(pEntitiesElem);
		}
	}

	// Remap SubMeshID attributes to match the sequential indices inside the split .msh
	{
		cXmlNodeListIterator itSub = pMeshElem->GetChildIterator();
		while(itSub.HasNext())
		{
			cXmlElement* pSubEl = itSub.Next()->ToElement();
			if(pSubEl == NULL) continue;
			tString sName = pSubEl->GetAttributeString("Name", "");
			std::map<tString, int>::iterator itIdx = mapNewSubMeshID.find(sName);
			if(itIdx != mapNewSubMeshID.end())
				pSubEl->SetAttributeInt("SubMeshID", itIdx->second);
		}
	}

	// Prune any <Child ID="..."/> on saved Bodies/SubMeshes that reference entities outside this part
	cXmlElement* vPruneContainers[3] = { pBodiesElem, pMeshElem, pEntitiesElem };
	for(int c = 0; c < 3; ++c)
	{
		cXmlNodeListIterator itObj = vPruneContainers[c]->GetChildIterator();
		while(itObj.HasNext())
		{
			cXmlElement* pObjEl = itObj.Next()->ToElement();
			if(pObjEl == NULL) continue;
			cXmlElement* pChildrenEl = pObjEl->GetFirstElement("Children");
			if(pChildrenEl == NULL) continue;

			std::vector<cXmlElement*> vToRemove;
			cXmlNodeListIterator itCh = pChildrenEl->GetChildIterator();
			while(itCh.HasNext())
			{
				cXmlElement* pCh = itCh.Next()->ToElement();
				if(pCh && pCh->GetValue() == "Child")
				{
					int lChildID = pCh->GetAttributeInt("ID", -1);
					if(setAllowedIDs.count(lChildID) == 0)
						vToRemove.push_back(pCh);
				}
			}
			for(size_t r = 0; r < vToRemove.size(); ++r)
				pChildrenEl->DestroyChild(vToRemove[r]);
		}
	}

	// Save Joints belonging to this part, detaching ParentBody to World (-1) if parent lives in another part
	for(size_t i = 0; i < aGroup.mvJoints.size(); ++i)
	{
		iEntityWrapperJoint* pJoint = aGroup.mvJoints[i];
		if(pJoint) pJoint->Save(pJointsElem);
	}
	{
		cXmlNodeListIterator itJ = pJointsElem->GetChildIterator();
		while(itJ.HasNext())
		{
			cXmlElement* pJEl = itJ.Next()->ToElement();
			if(pJEl == NULL) continue;
			int lParentBodyID = pJEl->GetAttributeInt("ConnectedParentBodyID", -1);
			if(lParentBodyID != -1 && aGroup.msetBodyIDs.count(lParentBodyID) == 0)
				pJEl->SetAttributeInt("ConnectedParentBodyID", -1);
		}
	}

	// 3. Save UserDefinedVariables for the chosen EntityType / EntitySubType
	cEditorUserClassDefinition* pDef = mpModelEditor->GetClassDefinitionManager()->GetDefinition(eUserClassDefinition_Entity);
	cEditorUserClassType* pType = pDef ? pDef->GetType(asTypeName) : NULL;
	cEditorUserClassSubType* pSubType = pType ? pType->GetSubType(asSubTypeName) : NULL;
	if(pType && pSubType == NULL && pType->GetSubTypeNum() > 0)
		pSubType = pType->GetSubType(0);

	cXmlElement* pXmlUserVars = pDoc->CreateChildElement("UserDefinedVariables");
	pXmlUserVars->SetAttributeString("EntityType", pType ? pType->GetName() : asTypeName);
	pXmlUserVars->SetAttributeString("EntitySubType", pSubType ? pSubType->GetName() : asSubTypeName);

	if(pSubType)
	{
		cEditorClassInstance* pInst = pSubType->CreateInstance(eEditorVarCategory_Type);
		if(pInst)
		{
			// Preserve existing user variable values when matching the open model's current type
			cEditorClassInstance* pCurClass = apWorld->GetClass();
			if(pCurClass && pCurClass->GetClass() == pSubType)
			{
				tVarValueMap mapVals;
				pCurClass->SaveValuesToMap(mapVals);
				pInst->LoadValuesFromMap(mapVals);
			}
			pInst->Save(pXmlUserVars);
			hplDelete(pInst);
		}
	}

	bool bOk = pDoc->SaveToFile(asOutEntPath);
	hplDelete(pDoc);
	return bOk;
}

//--------------------------------------------------------------------

bool cModelEditorWindowMultiJoint::ExportCompoundFile(cModelEditorWorld* apWorld,
													  const tString& asBaseName,
													  const std::vector<tWString>& avPartEntPaths,
													  const std::vector<tString>& avPartNames,
													  tWString& asOutCompoundPath)
{
	if(apWorld == NULL || avPartEntPaths.empty())
		return false;

	tWString sCompDir = cString::AddSlashAtEndW(mpModelEditor->GetHomeDir()) + _W("Compounds");
	if(cPlatform::FolderExists(sCompDir) == false)
		cPlatform::CreateFolder(sCompDir);

	asOutCompoundPath = cString::AddSlashAtEndW(sCompDir) + cString::To16Char(asBaseName) + _W(".expobj");

	// Compute overall model bounding volume for Level Editor cursor placement preview
	cVector3f vBVMin(-0.5f, 0.0f, -0.5f);
	cVector3f vBVMax(0.5f, 1.0f, 0.5f);
	if(apWorld->GetMesh() && apWorld->GetMesh()->GetBoundingVolume())
	{
		cBoundingVolume* pBV = apWorld->GetMesh()->GetBoundingVolume();
		vBVMin = pBV->GetMin();
		vBVMax = pBV->GetMax();
	}

	iXmlDocument* pDoc = mpModelEditor->GetEngine()->GetResources()->GetLowLevel()->CreateXmlDocument();
	pDoc->SetValue("Level");

	cXmlElement* pMapData = pDoc->CreateChildElement("MapData");
	pMapData->SetAttributeString("Name", "");

	// Origin is (0,0,0) because all split .ent parts share the exact model origin (0,0,0)
	cXmlElement* pMeta = pMapData->CreateChildElement("CompoundMeta");
	pMeta->SetAttributeVector3f("Origin", cVector3f(0.0f));
	pMeta->SetAttributeVector3f("LocalBVMin", vBVMin);
	pMeta->SetAttributeVector3f("LocalBVMax", vBVMax);
	pMeta->SetAttributeInt("ComponentCount", (int)avPartEntPaths.size());

	cXmlElement* pContents = pMapData->CreateChildElement("MapContents");

	cXmlElement* pFileIdx = pContents->CreateChildElement("FileIndex_Entities");
	pFileIdx->SetAttributeInt("NumOfFiles", (int)avPartEntPaths.size());

	cXmlElement* pEntities = pContents->CreateChildElement("Entities");
	cXmlElement* pMisc = pContents->CreateChildElement("Misc");

	cXmlElement* pCompound = pMisc->CreateChildElement("Compound");
	pCompound->SetAttributeInt("ID", 100);
	pCompound->SetAttributeString("Name", asBaseName);
	pCompound->SetAttributeVector3f("WorldPos", cVector3f(0.0f));
	pCompound->SetAttributeVector3f("Rotation", cVector3f(0.0f));
	pCompound->SetAttributeVector3f("Scale", cVector3f(1.0f));
	pCompound->SetAttributeString("Tag", "");

	for(size_t i = 0; i < avPartEntPaths.size(); ++i)
	{
		tWString sRelPath = mpModelEditor->GetPathRelToWD(avPartEntPaths[i]);
		tString sPathStr = cString::To8Char(sRelPath.empty() ? avPartEntPaths[i] : sRelPath);

		cXmlElement* pFile = pFileIdx->CreateChildElement("File");
		pFile->SetAttributeInt("Id", (int)i);
		pFile->SetAttributeString("Path", sPathStr);

		int lEntID = (int)i + 1;
		cXmlElement* pEnt = pEntities->CreateChildElement("Entity");
		pEnt->SetAttributeBool("Active", true);
		pEnt->SetAttributeBool("CastShadows", true);
		pEnt->SetAttributeInt("FileIndex", (int)i);
		pEnt->SetAttributeInt("ID", lEntID);
		pEnt->SetAttributeString("Name", avPartNames[i]);
		pEnt->SetAttributeVector3f("Rotation", cVector3f(0.0f));
		pEnt->SetAttributeVector3f("Scale", cVector3f(1.0f));
		pEnt->SetAttributeString("Tag", "");
		pEnt->SetAttributeVector3f("WorldPos", cVector3f(0.0f));
		pEnt->CreateChildElement("UserVariables");

		cXmlElement* pCompRef = pCompound->CreateChildElement("Component");
		pCompRef->SetAttributeInt("ID", lEntID);
	}

	bool bOk = pDoc->SaveToFile(asOutCompoundPath);
	hplDelete(pDoc);
	return bOk;
}

//--------------------------------------------------------------------

bool cModelEditorWindowMultiJoint::ExecuteSplitExport()
{
	cModelEditorWorld* pWorld = (cModelEditorWorld*)mpModelEditor->GetEditorWorld();
	if(pWorld == NULL || pWorld->GetMesh() == NULL || mvGroups.empty())
		return false;

	tWString sBaseNameW = TrimW(mpInputBaseName->GetText());
	tWString sOutDirW = TrimW(mpInputOutDir->GetText());
	if(sBaseNameW.empty())
	{
		mpModelEditor->ShowMessageBox(_W("Multi-Joint Export"), _W("Please enter a Base Name."), _W("OK"), _W(""), NULL, NULL);
		return false;
	}
	if(sOutDirW.empty())
	{
		mpModelEditor->ShowMessageBox(_W("Multi-Joint Export"), _W("Please specify an Output Folder."), _W("OK"), _W(""), NULL, NULL);
		return false;
	}

	if(cPlatform::FolderExists(sOutDirW) == false)
		cPlatform::CreateFolder(sOutDirW);

	int lPrimaryIdx = mpComboPrimary->GetSelectedItem();
	if(lPrimaryIdx < 0 || lPrimaryIdx >= (int)mvGroups.size())
		lPrimaryIdx = 0;

	// Build working copy of groups and assign all bodies, shapes, submeshes, and auxiliary entities
	std::vector<sJointGroupInfo> vParts = mvGroups;

	// Track which bodies/submeshes/aux are claimed by specific joint groups
	std::set<int> setClaimedBodies;
	std::set<int> setClaimedSubMeshes;
	std::set<int> setClaimedAux;

	tEntityWrapperMap& mapEnts = pWorld->GetEntities();

	// Resolve body ownership: if a dynamic body somehow appeared in multiple groups, keep first non-primary or primary
	for(size_t g = 0; g < vParts.size(); ++g)
	{
		std::set<int> setFilteredBodies;
		for(std::set<int>::iterator itB = vParts[g].msetBodyIDs.begin(); itB != vParts[g].msetBodyIDs.end(); ++itB)
		{
			if(setClaimedBodies.count(*itB) == 0)
			{
				setClaimedBodies.insert(*itB);
				setFilteredBodies.insert(*itB);
			}
		}
		vParts[g].msetBodyIDs = setFilteredBodies;
	}

	// Assign any unclaimed bodies (e.g., static mass==0 frame bodies) to the Primary Part
	for(tEntityWrapperMapIt it = mapEnts.begin(); it != mapEnts.end(); ++it)
	{
		iEntityWrapper* pEnt = it->second;
		if(pEnt && pEnt->GetTypeID() == eEditorEntityType_Body && setClaimedBodies.count(pEnt->GetID()) == 0)
		{
			vParts[lPrimaryIdx].msetBodyIDs.insert(pEnt->GetID());
			setClaimedBodies.insert(pEnt->GetID());
		}
	}

	// Collect each body's shapes and recursively attached SubMeshes / Lights / Billboards / Sounds / PS
	for(size_t g = 0; g < vParts.size(); ++g)
	{
		vParts[g].msetShapeIDs.clear();
		vParts[g].msetSubMeshIDs.clear();
		vParts[g].msetSubMeshNames.clear();
		vParts[g].msetAuxEntityIDs.clear();

		std::set<int> setVisited;
		for(std::set<int>::iterator itB = vParts[g].msetBodyIDs.begin(); itB != vParts[g].msetBodyIDs.end(); ++itB)
		{
			cEntityWrapperBody* pBody = (cEntityWrapperBody*)pWorld->GetEntity(*itB);
			if(pBody == NULL) continue;

			const tEntityWrapperList& lstShapes = pBody->GetComponents();
			for(tEntityWrapperList::const_iterator itS = lstShapes.begin(); itS != lstShapes.end(); ++itS)
			{
				if(*itS) vParts[g].msetShapeIDs.insert((*itS)->GetID());
			}

			CollectChildrenRecursive(pBody, setVisited,
									 vParts[g].msetSubMeshIDs,
									 vParts[g].msetSubMeshNames,
									 vParts[g].msetAuxEntityIDs);
		}

		setClaimedSubMeshes.insert(vParts[g].msetSubMeshIDs.begin(), vParts[g].msetSubMeshIDs.end());
		setClaimedAux.insert(vParts[g].msetAuxEntityIDs.begin(), vParts[g].msetAuxEntityIDs.end());
	}

	// Assign all unattached SubMeshes and unattached Lights/Billboards/Sounds/PS to Primary Part
	for(tEntityWrapperMapIt it = mapEnts.begin(); it != mapEnts.end(); ++it)
	{
		iEntityWrapper* pEnt = it->second;
		if(pEnt == NULL) continue;
		int lType = pEnt->GetTypeID();

		if(lType == eEditorEntityType_SubMesh && setClaimedSubMeshes.count(pEnt->GetID()) == 0)
		{
			vParts[lPrimaryIdx].msetSubMeshIDs.insert(pEnt->GetID());
			vParts[lPrimaryIdx].msetSubMeshNames.insert(pEnt->GetName());
			setClaimedSubMeshes.insert(pEnt->GetID());
		}
		else if((lType == eEditorEntityType_Light ||
				 lType == eEditorEntityType_Billboard ||
				 lType == eEditorEntityType_ParticleSystem ||
				 lType == eEditorEntityType_Sound) && setClaimedAux.count(pEnt->GetID()) == 0)
		{
			vParts[lPrimaryIdx].msetAuxEntityIDs.insert(pEnt->GetID());
			setClaimedAux.insert(pEnt->GetID());
		}
	}

	// Export each non-empty split part
	std::vector<tWString> vExportedEntPaths;
	std::vector<tString> vExportedPartNames;
	tWString sReport = _W("Exported split entities:\n");

	tWString sOutDirSlash = cString::AddSlashAtEndW(sOutDirW);

	for(size_t g = 0; g < vParts.size(); ++g)
	{
		if(vParts[g].msetSubMeshNames.empty())
		{
			sReport += _W(" - Skipped ") + cString::To16Char(vParts[g].msGroupLabel) + _W(" (no attached submeshes)\n");
			continue;
		}

		tWString sSuffixW = TrimW(mvRowInputSuffix[g]->GetText());
		if(sSuffixW.empty())
			sSuffixW = cString::To16Char(vParts[g].msDefaultSuffix);

		tWString sPartBaseW = sBaseNameW + sSuffixW;
		tWString sEntPath = sOutDirSlash + sPartBaseW + _W(".ent");
		tWString sMshPath = sOutDirSlash + sPartBaseW + _W(".msh");

		tString sType = "Object";
		tString sSubType = "Grab";
		int lTypeSel = mvRowComboType[g]->GetSelectedItem();
		if(lTypeSel >= 0 && lTypeSel < (int)mvRowTypeOptions[g].size())
		{
			sType = mvRowTypeOptions[g][lTypeSel].msType;
			sSubType = mvRowTypeOptions[g][lTypeSel].msSubType;
		}

		if(ExportSplitPart(pWorld, vParts[g], sType, sSubType, sEntPath, sMshPath))
		{
			vExportedEntPaths.push_back(sEntPath);
			vExportedPartNames.push_back(cString::To8Char(sPartBaseW));
			sReport += _W(" - ") + sPartBaseW + _W(".ent + .msh (") +
					   cString::To16Char(sType + (sSubType.empty() ? "" : "/" + sSubType)) + _W(")\n");
		}
		else
		{
			sReport += _W(" - FAILED: ") + sPartBaseW + _W(".ent\n");
		}
	}

	if(vExportedEntPaths.empty())
	{
		mpModelEditor->ShowMessageBox(_W("Multi-Joint Export"),
									  _W("No parts were exported. Make sure your joint child bodies have submeshes attached in Outline!"),
									  _W("OK"), _W(""), NULL, NULL);
		return false;
	}

	// Register output folder in FileSearcher so Level Editor can load the brand-new entities immediately
	mpModelEditor->GetEngine()->GetResources()->AddResourceDir(sOutDirW, false);

	if(mpCheckCompound && mpCheckCompound->IsChecked())
	{
		tWString sCompPath;
		if(ExportCompoundFile(pWorld, cString::To8Char(sBaseNameW), vExportedEntPaths, vExportedPartNames, sCompPath))
		{
			sReport += _W("\nLevel Editor Compound created:\n - [Compounds] -> ") + sBaseNameW +
					   _W("\nSwitch to Level Editor -> Entities -> [Compounds] to place the complete model in 1 click!");
		}
	}

	mpModelEditor->ShowMessageBox(_W("Multi-Joint Export Complete"), sReport, _W("OK"), _W(""), NULL, NULL);
	return true;
}

//--------------------------------------------------------------------

bool cModelEditorWindowMultiJoint::ApplySingleEntityGrabPreset()
{
	cModelEditorWorld* pWorld = (cModelEditorWorld*)mpModelEditor->GetEditorWorld();
	if(pWorld == NULL)
		return false;

	cEditorUserClassDefinition* pDef = mpModelEditor->GetClassDefinitionManager()->GetDefinition(eUserClassDefinition_Entity);
	cEditorUserClassType* pObjType = pDef ? pDef->GetType("Object") : NULL;
	cEditorUserClassSubType* pGrabSub = pObjType ? pObjType->GetSubType("Grab") : NULL;
	if(pGrabSub == NULL)
	{
		mpModelEditor->ShowMessageBox(_W("Grab Preset"), _W("Could not find Object / Grab entity type in EntityTypes.cfg."), _W("OK"), _W(""), NULL, NULL);
		return false;
	}

	pWorld->SetType(pGrabSub, true);
	cEditorClassInstance* pClass = pWorld->GetClass();
	if(pClass)
	{
		pClass->SetVarValue(_W("GrabUseDepth"), _W("false"));
		pClass->SetVarValue(_W("GrabMassMul"), _W("0.25"));
		pClass->SetVarValue(_W("GrabForceMul"), _W("1.2"));
		pClass->SetVarValue(_W("GrabTorqueMul"), _W("0.5"));
		pClass->SetVarValue(_W("GrabUseRotation"), _W("false"));
		pClass->SetVarValue(_W("GrabSkipNonOuterBodies"), _W("false"));
	}

	// Give dynamic jointed bodies smooth damping so drawers/doors don't jitter when grabbed
	int lTunedBodies = 0;
	tEntityWrapperMap& mapEnts = pWorld->GetEntities();
	for(tEntityWrapperMapIt it = mapEnts.begin(); it != mapEnts.end(); ++it)
	{
		iEntityWrapper* pEnt = it->second;
		if(pEnt && pEnt->GetTypeID() == eEditorEntityType_Body)
		{
			cEntityWrapperBody* pBody = (cEntityWrapperBody*)pEnt;
			if(pBody->GetMass() > 0.0001f)
			{
				if(pBody->GetLinearDamping() < 0.8f) pBody->SetLinearDamping(1.0f);
				if(pBody->GetAngularDamping() < 0.8f) pBody->SetAngularDamping(1.0f);
				++lTunedBodies;
			}
		}
	}

	pWorld->IncModifications();

	mpModelEditor->ShowMessageBox(_W("Single-Entity Grab Preset Applied"),
								  _W("Configured this model as Object / Grab (tuned GrabMassMul & damping on ") +
								  cString::ToStringW(lTunedBodies) +
								  _W(" dynamic bodies).\n\nAll Slider/Hinge/Ball joints can now be pulled inside one .ent in vanilla Amnesia (without SwingDoor locking). Save the model normally with Ctrl+S."),
								  _W("OK"), _W(""), NULL, NULL);
	return true;
}

//--------------------------------------------------------------------

bool cModelEditorWindowMultiJoint::Button_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == mpButtonExport)
	{
		ExecuteSplitExport();
	}
	else if(apWidget == mpButtonGrabPreset)
	{
		ApplySingleEntityGrabPreset();
	}
	else if(apWidget == mpButtonBrowseDir)
	{
		tWString sStartDir = TrimW(mpInputOutDir->GetText());
		if(sStartDir.empty() || cPlatform::FolderExists(sStartDir) == false)
			sStartDir = cString::AddSlashAtEndW(mpModelEditor->GetWorkingDir()) + _W("entities");

		tWStringList lstFilters;
		lstFilters.push_back(_W("*.ent"));
		mvBrowseFiles.clear();
		mpModelEditor->ShowLoadFilePicker(mvBrowseFiles, sStartDir, this, kGuiCallback(BrowseDir_Callback), _W("Entities (pick any file in target folder)"), lstFilters);
	}
	else if(apWidget == mpButtonClose)
	{
		SetActive(false);
	}

	return true;
}
kGuiCallbackDeclaredFuncEnd(cModelEditorWindowMultiJoint, Button_OnPressed);

//--------------------------------------------------------------------

bool cModelEditorWindowMultiJoint::BrowseDir_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal == 1 && mvBrowseFiles.empty() == false)
	{
		tWString sDir = cString::GetFilePathW(mvBrowseFiles.front());
		if(sDir.empty() == false)
		{
			msSelectedOutDir = sDir;
			mpInputOutDir->SetText(sDir);
		}
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cModelEditorWindowMultiJoint, BrowseDir_Callback);

//--------------------------------------------------------------------
