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

#include "ModelEditorWindowPhysicsTest.h"

#include "ModelEditor.h"
#include "ModelEditorWorld.h"

#include <algorithm>
#include <cstdio>

//------------------------------------------------------------------------------------

/////////////////////////////////////
// Static members init
bool cModelEditorWindowPhysicsTest::mbBuoyancyActive = false;
float cModelEditorWindowPhysicsTest::mfBuoyancyDensity = 100;
float cModelEditorWindowPhysicsTest::mfBuoyancyLinearViscosity = 0.2f; 
float cModelEditorWindowPhysicsTest::mfBuoyancyAngularViscosity = 0.2f;
cPlanef cModelEditorWindowPhysicsTest::mBuoyancySurface = cPlanef(0,1,0,-1);

//------------------------------------------------------------------------------------

/////////////////////////////////////////////////////////////////////////
// BODY PICKER
/////////////////////////////////////////////////////////////////////////

//------------------------------------------------------------------------------------

cBodyPicker::cBodyPicker()
{
	Clear();
}

void cBodyPicker::Clear()
{
	mfLastT = 100000.0f;
	mpPickedBody = NULL;
}

bool cBodyPicker::OnIntersect(iPhysicsBody *pBody,cPhysicsRayParams *apParams)
{
	if(pBody->GetMass()>0)
	{
		if(apParams->mfT < mfLastT)
		{
			mpPickedBody = pBody;
			mfLastT = apParams->mfT;
			mvPos = apParams->mvPoint;
			mfDist = apParams->mfDist;
		}
	}

	return true;
}

//------------------------------------------------------------------------------------

/////////////////////////////////////////////////////////////////////////
// RENDER CALLBACK
/////////////////////////////////////////////////////////////////////////

//------------------------------------------------------------------------------------

void cPhysicsTestRenderCallback::OnPostSolidDraw(cRendererCallbackFunctions* apFunctions)
{
	cMeshEntity* pEntity = mpWindow->mpTestEntity;

	apFunctions->SetDepthTest(true);
	apFunctions->SetDepthWrite(false);
	apFunctions->SetBlendMode(eMaterialBlendMode_None);

	apFunctions->SetProgram(NULL);
	apFunctions->SetTextureRange(NULL, 0);
	apFunctions->SetMatrix(NULL);

	if(mbDrawDebug)
	{
		mpWindow->mpTestPhysicsWorld->RenderDebugGeometry(apFunctions->GetLowLevelGfx(), cColor(1,1,1,1));
		std::vector<iPhysicsJoint*>& vJoints = mpWindow->mvJoints;

		for(size_t i=0;i<vJoints.size(); ++i)
		{
			iPhysicsJoint *pJoint = vJoints[i];
            
			cVector3f vPivot = pJoint->GetPivotPoint();
			apFunctions->GetLowLevelGfx()->DrawSphere(vPivot,0.2f,cColor(1,0,0,1));
			apFunctions->GetLowLevelGfx()->DrawLine(vPivot,vPivot + pJoint->GetPinDir()*0.25 ,cColor(0,1,0,1));
		}
	}

	if(mbDrawSkeleton && pEntity && pEntity->GetMesh()->GetSkeleton())
	{
		apFunctions->SetDepthTest(false);
		
		cNode3DIterator it = mpWindow->mpTestEntity->GetBoneStateRoot()->GetChildIterator();

		while(it.HasNext())
		{
			cNode3D *pChild = static_cast<cNode3D*>(it.Next());
			DrawSkeletonRec(apFunctions ,pChild);
		}
	}

	apFunctions->SetDepthTest(true);

	if(mpBodyPicker->mpPickedBody==NULL) return;

	apFunctions->GetLowLevelGfx()->DrawSphere(mpBodyPicker->mvPos,0.1f, cColor(1,0,0,1));
	apFunctions->GetLowLevelGfx()->DrawSphere(mvDragPos,0.1f, cColor(1,0,0,1));

	apFunctions->GetLowLevelGfx()->DrawLine(mpBodyPicker->mvPos, mvDragPos, cColor(1,1,1,1));
}

//------------------------------------------------------------------------------------

void cPhysicsTestRenderCallback::DrawSkeletonRec(cRendererCallbackFunctions* apFunctions, cNode3D* apBoneState)
{
	cVector3f vCameraSpacePos = cMath::MatrixMul(apFunctions->GetFrustum()->GetViewMatrix(), apBoneState->GetWorldPosition());		
	float fSize = cMath::Min(-0.01f * vCameraSpacePos.z, 0.03f);
	apFunctions->GetLowLevelGfx()->DrawSphere(apBoneState->GetWorldPosition(),fSize,cColor(1,0,0,1));
	
	
	cNode3DIterator it = apBoneState->GetChildIterator();
	while(it.HasNext())
	{
		cNode3D *pChild = static_cast<cNode3D*>(it.Next());
		apFunctions->GetLowLevelGfx()->DrawLine(apBoneState->GetWorldPosition(), pChild->GetWorldPosition(), cColor(1,1));
		DrawSkeletonRec(apFunctions, pChild);
	}
}

//------------------------------------------------------------------------------------

/////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
/////////////////////////////////////////////////////////////////////////

//------------------------------------------------------------------------------------

cModelEditorWindowPhysicsTest::cModelEditorWindowPhysicsTest(iEditorBase* apEditor, iFrameBuffer* apFB): iEditorWindow(apEditor, 
																													   "Physics Test Window"),
																										 iEditorViewport(apEditor, 
																														 apEditor->GetEngine()->GetScene()->CreateWorld("PhysicsTestWorld"), 
																														 apFB)
{
	mpTestWorld = mpEngineViewport->GetWorld();
	mpTestEntity = NULL;
	mpMainLight = NULL;
	mpBackLight = NULL;

	mpPrevAttention = NULL;

	mpAnimBarFrame = NULL;
	mpBtnAnimPlayPause = NULL;
	mpBtnAnimReset = NULL;
	mpAnimTrackFrame = NULL;
	mpLblAnimTime = NULL;
	mpBtnSetSpecial = NULL;
	mpBtnAddStepEv = NULL;
	mpBtnAddSoundEv = NULL;
	mbAnimPaused = false;
	mbScrubbingAnim = false;
	mfPendingSoundEventTime = 0.0f;

	mbViewMode = false;

	mRenderCallback.mpBodyPicker = &mBodyPicker;
	mRenderCallback.mpWindow = this;
}

//------------------------------------------------------------------------------------

cModelEditorWindowPhysicsTest::~cModelEditorWindowPhysicsTest()
{
	cScene* pScene = mpEditor->GetEngine()->GetScene();
	cPhysics* pPhysics = mpEngine->GetPhysics();

	if(mpTestEntity)
	{
		mpTestWorld->DestroyMeshEntity(mpTestEntity);
		mpTestEntity = NULL;
	}
	mpEngineViewport->SetWorld(NULL);
	mpTestWorld->SetPhysicsWorld(NULL);
	pPhysics->DestroyWorld(mpTestPhysicsWorld);
	pScene->DestroyWorld(mpTestWorld);
}

//------------------------------------------------------------------------------------

/////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
/////////////////////////////////////////////////////////////////////////

//------------------------------------------------------------------------------------

void cModelEditorWindowPhysicsTest::SetSelectedAnimation(int alX)
{
	if(mpInpAnimations)
		mpInpAnimations->SetValue(alX);
}

int cModelEditorWindowPhysicsTest::GetSelectedAnimation()
{
	return mpInpAnimations->GetValue();
}

//------------------------------------------------------------------------------------

/////////////////////////////////////////////////////////////////////////
// PROTECTED METHODS
/////////////////////////////////////////////////////////////////////////

//------------------------------------------------------------------------------------

bool cModelEditorWindowPhysicsTest::WindowSpecificInputCallback(iEditorInput* apInput)
{
	bool bBuoyancyUpdated = false;

	if(apInput==mpInpAnimations)
	{
		int lAnim = mpInpAnimations->GetValue();
		mbAnimPaused = false;
		if(lAnim<=0)
		{
			if(mpTestEntity)
				mpTestEntity->Stop();
		}
		else
		{
			lAnim--;
			if(mpTestEntity)
			{
				mpTestEntity->Play(lAnim, true,true);
				if(cAnimationState* pSt = mpTestEntity->GetAnimationState(lAnim))
					pSt->SetPaused(false);
			}
		}
		UpdateAnimScrubberUI();
	}
	else if(apInput==mpInpShowDebug)
		mRenderCallback.mbDrawDebug = mpInpShowDebug->GetValue();
	else if(apInput==mpInpShowSkeleton)
		mRenderCallback.mbDrawSkeleton = mpInpShowSkeleton->GetValue();
	else if(apInput==mpInpMainLight)
		mpMainLight->SetVisible(mpInpMainLight->GetValue());
	else if(apInput==mpInpBackLight)
		mpBackLight->SetVisible(mpInpBackLight->GetValue());
	else if(apInput==mpInpBuoyancyActive)
	{
		mbBuoyancyActive = mpInpBuoyancyActive->GetValue();
		bBuoyancyUpdated = true;
	}
	else if(apInput==mpInpBuoyancyDensity)
	{
		mfBuoyancyDensity = mpInpBuoyancyDensity->GetValue();
		bBuoyancyUpdated = true;
	}
	else if(apInput==mpInpBuoyancyAngularViscosity)
	{
		mfBuoyancyAngularViscosity = mpInpBuoyancyAngularViscosity->GetValue();
		bBuoyancyUpdated = true;
	}
	else if(apInput==mpInpBuoyancyLinearViscosity)
	{
		mfBuoyancyLinearViscosity = mpInpBuoyancyLinearViscosity->GetValue();
		bBuoyancyUpdated = true;
	}
	else if(apInput==mpInpBuoyancySurfaceHeight)
	{
		mBuoyancySurface.d = -mpInpBuoyancySurfaceHeight->GetValue();
		bBuoyancyUpdated = true;
	}

	if(bBuoyancyUpdated)
		UpdateBuoyancy();
		

	return true;
}

//------------------------------------------------------------------------------------

void cModelEditorWindowPhysicsTest::SetUpRender()
{
	AddViewportCallback(&mRenderCallback);

	cScene* pScene = mpEngine->GetScene();
	cPhysics* pPhysics = mpEngine->GetPhysics();
	
	mpMainLight = mpTestWorld->CreateLightPoint("", "", false);
	mpMainLight->SetPosition(cVector3f(0,2, 3));
	mpMainLight->SetRadius(20);
	mpMainLight->SetDiffuseColor(cColor(1));
	mpMainLight->SetVisible(true);

	mpBackLight = mpTestWorld->CreateLightPoint("", "", false);
	mpBackLight->SetPosition(cVector3f(0,1, -3));
	mpBackLight->SetRadius(20);
	mpBackLight->SetDiffuseColor(cColor(1));
	mpBackLight->SetVisible(true);


	mCamera.SetCameraType(eEditorCameraType_Orbit);
	mCamera.SetCameraPosition(cVector3f(0,2,3));
	mCamera.SetTargetPosition(cVector3f(0));
	mCamera.SetZoom(-1, true);
	mCamera.UpdateCamera(0);
	mCamera.LockToGrid(false);

	mpTestPhysicsWorld = pPhysics->CreateWorld(true);
	mpTestPhysicsWorld->SetAccuracyLevel(ePhysicsAccuracy_Medium);
	mpTestPhysicsWorld->SetWorldSize(-30,30);
	mpTestPhysicsWorld->SetMaxTimeStep(1.0f / 60.0f);

	mpTestWorld->SetPhysicsWorld(mpTestPhysicsWorld);

	/////////////////
	//Floor and water
	cMeshManager* pMgr = mpEngine->GetResources()->GetMeshManager();
	cMesh* pMesh = pMgr->CreateMesh("editor_rect.dae");
	mpFloor = mpTestWorld->CreateMeshEntity("Floor",pMesh,true);
	mpFloor->SetMatrix(cMath::MatrixScale(6));
	mpFloor->SetVisible(true);

	pMesh = pMgr->CreateMesh("editor_water_plane.dae");
	mpWater = mpTestWorld->CreateMeshEntity("Water",pMesh,true);
	mpWater->SetMatrix(cMath::MatrixScale(6));
	mpWater->SetVisible(false);

	mpTestWorld->Compile(false);
}

//------------------------------------------------------------------------------------

void cModelEditorWindowPhysicsTest::SetUpModel()
{
	mpInpAnimations->SetValue(0);

	cModelEditorWorld* pModel = (cModelEditorWorld*) mpEditor->GetEditorWorld();
	if(pModel->GetEntities().size()==0 || pModel->GetMesh()==NULL) return;

	tWString sFullPath = cString::To16Char(pModel->GetMeshFilename());
	cEngine* pEngine = mpEditor->GetEngine();
	cResources* pRes = pEngine->GetResources();
	iXmlDocument* pDoc = pRes->GetLowLevel()->CreateXmlDocument();
	pModel->Save(pDoc);

	cEditorEntityLoader* pLoader = mpEditor->GetEngineEntityLoader();
	
	mpTestEntity = (cMeshEntity*)pLoader->LoadEntityFromElement(0,
																"TestEntity",
																pDoc, 
																mpTestWorld,
																"",sFullPath, 
																true, true, true, true, true);
	mvJoints = pLoader->GetJoints();
	if(mpTestEntity==NULL)
		mpTestEntity->SetSourceFile("");
	mpTestEntity->SetVisible(true);

	// Populate animations list
	for(int i=0;i<mpTestEntity->GetAnimationStateNum();++i)
	{
		cAnimationState* pAnimState = mpTestEntity->GetAnimationState(i);
		
		mpInpAnimations->AddValue(cString::To16Char(pAnimState->GetName()));

		pAnimState->SetSpeed(pAnimState->GetBaseSpeed());
		pAnimState->SetActive(false);
		pAnimState->SetLoop(true);
	}
	mpFloor->SetPosition(cVector3f(0,mpTestEntity->GetBoundingVolume()->GetMin().y -0.2f,0));

	cMatrixf mtxOffset = cMath::MatrixTranslate(cVector3f(0,-0.05f,0));
	iCollideShape *pShape = mpTestPhysicsWorld->CreateBoxShape(cVector3f(12,0.1f, 12),&mtxOffset);
	mpFloorBody = mpTestPhysicsWorld->CreateBody("Floor", pShape);
	mpFloorBody->Enable();
	mpFloorBody->SetActive(true);
	mpFloorBody->SetPosition(mpFloor->GetWorldPosition());

	cPhysicsBodyIterator bodyIt = mpTestPhysicsWorld->GetBodyIterator();
	while(bodyIt.HasNext())
	{
		iPhysicsBody *pBody = bodyIt.Next();
		pBody->Enable();
		pBody->SetActive(true);
	}

	pRes->DestroyXmlDocument(pDoc);

	UpdateBuoyancy();
}

//------------------------------------------------------------------------------------

void cModelEditorWindowPhysicsTest::UpdateBuoyancy()
{
	cPhysicsBodyIterator bodyIt = mpTestPhysicsWorld->GetBodyIterator();
	while(bodyIt.HasNext())
	{
		iPhysicsBody *pBody = bodyIt.Next();
		if(pBody==mpFloorBody)
			continue;

		pBody->SetBuoyancyActive(mbBuoyancyActive);
		pBody->SetBuoyancyDensity(mfBuoyancyDensity);
		pBody->SetBuoyancyAngularViscosity(mfBuoyancyAngularViscosity);
		pBody->SetBuoyancyLinearViscosity(mfBuoyancyLinearViscosity);
		pBody->SetBuoyancySurface(mBuoyancySurface);
	}

	mpWater->SetPosition(cVector3f(0,-mBuoyancySurface.d,0));
	mpWater->SetVisible(mbBuoyancyActive);
}

//------------------------------------------------------------------------------------

void cModelEditorWindowPhysicsTest::OnSetActive(bool abX)
{
	cScene* pScene = mpEditor->GetEngine()->GetScene();
	if(abX)
	{
		SetUpRender();
		SetUpModel();

 		pScene->SetCurrentListener(mpEngineViewport);
		mpInpAnimations->SetValue(((cModelEditor*)mpEditor)->GetLastSelectedAnimation());
	}
	else
	{
		pScene->SetCurrentListener(mpEditor->GetEngineViewport());
		((cModelEditor*)mpEditor)->SetLastSelectedAnimation(mpInpAnimations->GetValue());
	}
		

	SetViewportActive(abX);

	mpEditor->SetFlags(eEditorFlag_ViewportsDisabled, abX);
}

//------------------------------------------------------------------------------------

void cModelEditorWindowPhysicsTest::OnInitLayout()
{
	mpBGFrame->SetPosition(mpEditor->GetLayoutVec3f(eLayoutVec3_ViewportAreaPos));
	mpBGFrame->SetSize(mpEditor->GetLayoutVec2f(eLayoutVec2_ViewportAreaSize));
	mpBGFrame->SetClipActive(false);
	mpBGFrame->SetDrawFrame(true);

	float fUpperBorder = 6;
	cVector3f vPos = cVector3f(10, fUpperBorder, 0.1f);

	mpInpShowDebug = CreateInputBool(vPos, _W("Physics Debug"), "", mpBGFrame);
	vPos.y += mpInpShowDebug->GetSize().y + 8;
	mpInpShowSkeleton = CreateInputBool(vPos, _W("Skeleton"), "", mpBGFrame);

	vPos.y = fUpperBorder - 1;
	vPos.x = 132;

	mpInpAnimations = CreateInputEnum(vPos, _W("Anim"), "", tWStringList(), mpBGFrame, 110);
	mpInpAnimations->SetLayoutStyle(eEditorInputLayoutStyle_RowLabelOnLeft);
	mpInpAnimations->UpdateLayout();
	mpInpAnimations->AddValue(_W("None"));

	mpInpMainLight = CreateInputBool(cVector3f(132, 32, 0.1f), _W("Main Light"), "", mpBGFrame);
	mpInpBackLight = CreateInputBool(cVector3f(226, 32, 0.1f), _W("Back Light"), "", mpBGFrame);

	mpInpMainLight->SetValue(true, false);
	mpInpBackLight->SetValue(true, false);

	mpInpBuoyancyActive = CreateInputBool(cVector3f(318, fUpperBorder, 0.1f), _W("Buoyancy"), "", mpBGFrame);

	vPos = cVector3f(414, fUpperBorder - 1, 0.1f);
	mpInpBuoyancyDensity = CreateInputNumber(vPos, _W("Density"), "", mpBGFrame, 50, 1);
	mpInpBuoyancyDensity->SetLayoutStyle(eEditorInputLayoutStyle_RowLabelOnLeft);
	mpInpBuoyancyDensity->SetTabWidth(54);
	mpInpBuoyancyDensity->UpdateLayout();
	mpInpBuoyancySurfaceHeight = CreateInputNumber(vPos + cVector3f(0, mpInpBuoyancyDensity->GetSize().y + 5, 0), _W("Height"), "", mpBGFrame, 50, 0.1f);
	mpInpBuoyancySurfaceHeight->SetLayoutStyle(eEditorInputLayoutStyle_RowLabelOnLeft);
	mpInpBuoyancySurfaceHeight->SetTabWidth(54);
	mpInpBuoyancySurfaceHeight->UpdateLayout();

	vPos = cVector3f(528, fUpperBorder - 1, 0.1f);
	mpInpBuoyancyAngularViscosity = CreateInputNumber(vPos, _W("Ang.Visc"), "", mpBGFrame, 50, 0.1f);
	mpInpBuoyancyAngularViscosity->SetLayoutStyle(eEditorInputLayoutStyle_RowLabelOnLeft);
	mpInpBuoyancyAngularViscosity->SetTabWidth(60);
	mpInpBuoyancyAngularViscosity->UpdateLayout();
	mpInpBuoyancyLinearViscosity = CreateInputNumber(vPos + cVector3f(0, mpInpBuoyancyAngularViscosity->GetSize().y + 5, 0), _W("Lin.Visc"), "", mpBGFrame, 50, 0.1f);
	mpInpBuoyancyLinearViscosity->SetLayoutStyle(eEditorInputLayoutStyle_RowLabelOnLeft);
	mpInpBuoyancyLinearViscosity->SetTabWidth(60);
	mpInpBuoyancyLinearViscosity->UpdateLayout();

	mpInpBuoyancyActive->SetValue(mbBuoyancyActive, false);
	mpInpBuoyancyDensity->SetValue(mfBuoyancyDensity, false);
	mpInpBuoyancySurfaceHeight->SetValue(-mBuoyancySurface.d, false);
	mpInpBuoyancyAngularViscosity->SetValue(mfBuoyancyAngularViscosity, false);
	mpInpBuoyancyLinearViscosity->SetValue(mfBuoyancyLinearViscosity, false);

	///////////////////////////////////////////
	// Animation Event Timeline Scrubber Bar
	mpAnimBarFrame = mpSet->CreateWidgetFrame(cVector3f(2, 62, 0.2f), cVector2f(mpBGFrame->GetSize().x - 4.0f, 34.0f), true, mpBGFrame);
	mpAnimBarFrame->SetDrawBackground(true);

	mpBtnAnimPlayPause = mpSet->CreateWidgetButton(cVector3f(6, 5, 0.2f), cVector2f(54, 24), _W("Pause"), mpAnimBarFrame);
	mpBtnAnimPlayPause->SetDefaultFontSize(cVector2f(11.0f));
	mpBtnAnimPlayPause->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(AnimScrubButton_Pressed));

	mpBtnAnimReset = mpSet->CreateWidgetButton(cVector3f(64, 5, 0.2f), cVector2f(28, 24), _W("|<"), mpAnimBarFrame);
	mpBtnAnimReset->SetDefaultFontSize(cVector2f(11.0f));
	mpBtnAnimReset->SetToolTip(_W("Rewind animation to 0.00s"));
	mpBtnAnimReset->SetToolTipEnabled(true);
	mpBtnAnimReset->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(AnimScrubButton_Pressed));

	mpAnimTrackFrame = mpSet->CreateWidgetFrame(cVector3f(98, 5, 0.2f), cVector2f(260, 24), true, mpAnimBarFrame);
	mpAnimTrackFrame->SetDrawBackground(true);
	mpAnimTrackFrame->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(AnimTrack_OnDraw));
	mpAnimTrackFrame->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(AnimTrack_MouseDown));
	mpAnimTrackFrame->AddCallback(eGuiMessage_MouseMove, this, kGuiCallback(AnimTrack_MouseMove));
	mpAnimTrackFrame->AddCallback(eGuiMessage_MouseUp, this, kGuiCallback(AnimTrack_MouseUp));
	mpAnimTrackFrame->SetToolTip(_W("Click or drag to scrub animation frame-by-frame (Gold = SpecialEventTime, Cyan = PlaySound, Green = Step)"));
	mpAnimTrackFrame->SetToolTipEnabled(true);

	mpLblAnimTime = mpSet->CreateWidgetLabel(cVector3f(364, 9, 0.2f), cVector2f(98, 18), _W("0.00s / 0.00s"), mpAnimBarFrame);
	mpLblAnimTime->SetDefaultFontSize(cVector2f(11.0f));

	mpBtnSetSpecial = mpSet->CreateWidgetButton(cVector3f(468, 5, 0.2f), cVector2f(84, 24), _W("Set Special"), mpAnimBarFrame);
	mpBtnSetSpecial->SetDefaultFontSize(cVector2f(11.0f));
	mpBtnSetSpecial->SetToolTip(_W("Set this animation's SpecialEventTime to the current playhead timestamp"));
	mpBtnSetSpecial->SetToolTipEnabled(true);
	mpBtnSetSpecial->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(AnimScrubButton_Pressed));

	mpBtnAddStepEv = mpSet->CreateWidgetButton(cVector3f(556, 5, 0.2f), cVector2f(72, 24), _W("+ Step Ev"), mpAnimBarFrame);
	mpBtnAddStepEv->SetDefaultFontSize(cVector2f(11.0f));
	mpBtnAddStepEv->SetToolTip(_W("Add a timed Step (footstep) event at the current playhead timestamp"));
	mpBtnAddStepEv->SetToolTipEnabled(true);
	mpBtnAddStepEv->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(AnimScrubButton_Pressed));

	mpBtnAddSoundEv = mpSet->CreateWidgetButton(cVector3f(632, 5, 0.2f), cVector2f(84, 24), _W("+ Sound Ev"), mpAnimBarFrame);
	mpBtnAddSoundEv->SetDefaultFontSize(cVector2f(11.0f));
	mpBtnAddSoundEv->SetToolTip(_W("Browse for a .snt sound and stamp a timed PlaySound event at the current playhead"));
	mpBtnAddSoundEv->SetToolTipEnabled(true);
	mpBtnAddSoundEv->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(AnimScrubButton_Pressed));

	LayoutAnimScrubberBar();
	UpdateAnimScrubberUI();

	SetEngineViewportPositionAndSize(0, mpFB->GetSize());
	CreateGuiViewport(mpBGFrame);
	SetGuiViewportPos(cVector3f(2, 98, 0.1f));
	SetGuiViewportSize(cVector2f(mpBGFrame->GetSize() - cVector2f(4, 100)));
	UpdateViewport();
	SetViewportActive(true);
	mCamera.LockToGrid(false);

}

//------------------------------------------------------------------------------------

void cModelEditorWindowPhysicsTest::LayoutAnimScrubberBar()
{
	if(mpAnimBarFrame == NULL || mpBGFrame == NULL)
		return;

	float fBarW = cMath::Max(420.0f, mpBGFrame->GetSize().x - 4.0f);
	mpAnimBarFrame->SetSize(cVector2f(fBarW, 34.0f));

	if(mpSet && mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme())
	{
		const cGuiSkinThemeColors& tc = mpSet->GetSkin()->GetThemeColors();
		mpAnimBarFrame->SetBackGroundColor(tc.mCardSurface);
		if(mpAnimTrackFrame) mpAnimTrackFrame->SetBackGroundColor(tc.mInputWell);
		if(mpLblAnimTime)    mpLblAnimTime->SetDefaultFontColor(tc.mTextPrimary);
	}

	const float fRightButtonsW = 98.0f + 84.0f + 72.0f + 84.0f + 26.0f;
	float fTrackX = 98.0f;
	float fTrackW = cMath::Max(80.0f, fBarW - fTrackX - fRightButtonsW);

	if(mpAnimTrackFrame)
	{
		mpAnimTrackFrame->SetPosition(cVector3f(fTrackX, 5.0f, 0.2f));
		mpAnimTrackFrame->SetSize(cVector2f(fTrackW, 24.0f));
	}

	float fX = fTrackX + fTrackW + 8.0f;
	if(mpLblAnimTime)   { mpLblAnimTime->SetPosition(cVector3f(fX, 9.0f, 0.2f)); fX += 100.0f; }
	if(mpBtnSetSpecial) { mpBtnSetSpecial->SetPosition(cVector3f(fX, 5.0f, 0.2f)); fX += 88.0f; }
	if(mpBtnAddStepEv)  { mpBtnAddStepEv->SetPosition(cVector3f(fX, 5.0f, 0.2f)); fX += 76.0f; }
	if(mpBtnAddSoundEv) { mpBtnAddSoundEv->SetPosition(cVector3f(fX, 5.0f, 0.2f)); }
}

//------------------------------------------------------------------------------------

cAnimationState* cModelEditorWindowPhysicsTest::GetActiveAnimState()
{
	if(mpTestEntity == NULL || mpInpAnimations == NULL)
		return NULL;
	int lAnim = mpInpAnimations->GetValue() - 1;
	if(lAnim < 0 || lAnim >= mpTestEntity->GetAnimationStateNum())
		return NULL;
	return mpTestEntity->GetAnimationState(lAnim);
}

//------------------------------------------------------------------------------------

int cModelEditorWindowPhysicsTest::FindActiveModelAnimIndex()
{
	cAnimationState* pSt = GetActiveAnimState();
	if(pSt == NULL || mpEditor == NULL) return -1;
	cModelEditorWorld* pWorld = (cModelEditorWorld*)mpEditor->GetEditorWorld();
	if(pWorld == NULL) return -1;
	tAnimWrapperVec& vAnims = pWorld->GetAnimations();
	for(int i = 0; i < (int)vAnims.size(); ++i)
	{
		if(vAnims[i].GetName() == pSt->GetName())
			return i;
	}
	return -1;
}

//------------------------------------------------------------------------------------

void cModelEditorWindowPhysicsTest::UpdateAnimScrubberUI()
{
	cAnimationState* pSt = GetActiveAnimState();
	bool bHasAnim = (pSt != NULL && pSt->GetLength() > 0.0001f);
	bool bCanAuthor = (bHasAnim && FindActiveModelAnimIndex() >= 0);

	if(mpBtnAnimPlayPause)
	{
		mpBtnAnimPlayPause->SetEnabled(bHasAnim);
		mpBtnAnimPlayPause->SetText((bHasAnim && mbAnimPaused) ? _W("Play") : _W("Pause"));
	}
	if(mpBtnAnimReset)  mpBtnAnimReset->SetEnabled(bHasAnim);
	if(mpBtnSetSpecial) mpBtnSetSpecial->SetEnabled(bCanAuthor);
	if(mpBtnAddStepEv)  mpBtnAddStepEv->SetEnabled(bCanAuthor);
	if(mpBtnAddSoundEv) mpBtnAddSoundEv->SetEnabled(bCanAuthor);

	if(mpLblAnimTime)
	{
		if(bHasAnim)
		{
			char szBuf[48];
			snprintf(szBuf, sizeof(szBuf), "%.2fs / %.2fs", pSt->GetTimePosition(), pSt->GetLength());
			mpLblAnimTime->SetText(cString::To16Char(tString(szBuf)));
		}
		else
		{
			mpLblAnimTime->SetText(_W("No anim active"));
		}
	}
}

//------------------------------------------------------------------------------------

void cModelEditorWindowPhysicsTest::ScrubToMouseX(float afAbsMouseX)
{
	cAnimationState* pSt = GetActiveAnimState();
	if(pSt == NULL || mpAnimTrackFrame == NULL) return;
	float fLen = pSt->GetLength();
	if(fLen <= 0.0001f) return;

	float fTrackLeft = mpAnimTrackFrame->GetGlobalPosition().x + 4.0f;
	float fTrackW = cMath::Max(1.0f, mpAnimTrackFrame->GetSize().x - 8.0f);
	float fT = cMath::Clamp((afAbsMouseX - fTrackLeft) / fTrackW, 0.0f, 1.0f);

	pSt->SetPaused(true);
	mbAnimPaused = true;
	float fTargetT = fT * fLen;
	if(pSt->IsLooping() && fTargetT >= fLen)
		fTargetT = cMath::Max(0.0f, fLen - 1e-4f);
	pSt->SetTimePosition(fTargetT);
	if(mpTestEntity)
		mpTestEntity->UpdateLogic(0.0f);

	UpdateAnimScrubberUI();
}

//------------------------------------------------------------------------------------

bool cModelEditorWindowPhysicsTest::AnimScrubButton_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	cAnimationState* pSt = GetActiveAnimState();
	if(pSt == NULL) return true;

	if(apWidget == mpBtnAnimPlayPause)
	{
		mbAnimPaused = !mbAnimPaused;
		pSt->SetPaused(mbAnimPaused);
		UpdateAnimScrubberUI();
	}
	else if(apWidget == mpBtnAnimReset)
	{
		pSt->SetTimePosition(0.0f);
		if(mpTestEntity) mpTestEntity->UpdateLogic(0.0f);
		UpdateAnimScrubberUI();
	}
	else if(apWidget == mpBtnSetSpecial)
	{
		int lIdx = FindActiveModelAnimIndex();
		if(lIdx >= 0)
		{
			cModelEditorWorld* pWorld = (cModelEditorWorld*)mpEditor->GetEditorWorld();
			float fT = pSt->GetTimePosition();
			pWorld->GetAnimations()[lIdx].SetSpecialEventTime(fT);
			pSt->SetSpecialEventTime(fT);
			pWorld->IncModifications();
		}
	}
	else if(apWidget == mpBtnAddStepEv)
	{
		int lIdx = FindActiveModelAnimIndex();
		if(lIdx >= 0)
		{
			cModelEditorWorld* pWorld = (cModelEditorWorld*)mpEditor->GetEditorWorld();
			cAnimationWrapper& anim = pWorld->GetAnimations()[lIdx];
			anim.AddEvent();
			cAnimationEventWrapper* pEv = anim.GetEvent((int)anim.GetEvents().size() - 1);
			if(pEv)
			{
				pEv->SetTime(pSt->GetTimePosition());
				pEv->SetType("Step");
				pEv->SetValue("");
			}
			if(cAnimationEvent* pLiveEv = pSt->CreateEvent())
			{
				pLiveEv->mfTime = pSt->GetTimePosition();
				pLiveEv->mType = eAnimationEventType_Step;
				pLiveEv->msValue = "";
			}
			pWorld->IncModifications();
		}
	}
	else if(apWidget == mpBtnAddSoundEv)
	{
		mfPendingSoundEventTime = pSt->GetTimePosition();
		tWString sDir = msLastAnimSoundDir.empty() ? (mpEditor->GetWorkingDir() + _W("sounds")) : msLastAnimSoundDir;
		tWStringList lstFilters;
		lstFilters.push_back(_W("*.snt"));
		mvPickedAnimSounds.clear();
		mpEditor->ShowLoadFilePicker(mvPickedAnimSounds, sDir, this, kGuiCallback(AnimEventSoundBrowse_Callback), _W("Sound Entities"), lstFilters);
	}

	return true;
}
kGuiCallbackDeclaredFuncEnd(cModelEditorWindowPhysicsTest, AnimScrubButton_Pressed);

//------------------------------------------------------------------------------------

bool cModelEditorWindowPhysicsTest::AnimEventSoundBrowse_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal != 1 || mvPickedAnimSounds.empty())
		return true;

	tWString sFullPath = mvPickedAnimSounds.front();
	msLastAnimSoundDir = cString::GetFilePathW(sFullPath);

	tString sUtf8 = cString::ReplaceCharTo(cString::To8Char(sFullPath), "\\", "/");
	tString sSoundVal = cString::SetFileExt(cString::GetFileName(sUtf8), "");
	size_t lSoundsPos = cString::ToLowerCase(sUtf8).rfind("/sounds/");
	if(lSoundsPos != tString::npos)
		sSoundVal = cString::SetFileExt(sUtf8.substr(lSoundsPos + 8), "");

	int lIdx = FindActiveModelAnimIndex();
	if(lIdx >= 0)
	{
		cModelEditorWorld* pWorld = (cModelEditorWorld*)mpEditor->GetEditorWorld();
		cAnimationWrapper& anim = pWorld->GetAnimations()[lIdx];
		anim.AddEvent();
		cAnimationEventWrapper* pEv = anim.GetEvent((int)anim.GetEvents().size() - 1);
		if(pEv)
		{
			pEv->SetTime(mfPendingSoundEventTime);
			pEv->SetType("PlaySound");
			pEv->SetValue(sSoundVal);
		}
		if(cAnimationState* pSt = GetActiveAnimState())
		{
			if(cAnimationEvent* pLiveEv = pSt->CreateEvent())
			{
				pLiveEv->mfTime = mfPendingSoundEventTime;
				pLiveEv->mType = eAnimationEventType_PlaySound;
				pLiveEv->msValue = sSoundVal;
			}
		}
		pWorld->IncModifications();
	}

	return true;
}
kGuiCallbackDeclaredFuncEnd(cModelEditorWindowPhysicsTest, AnimEventSoundBrowse_Callback);

//------------------------------------------------------------------------------------

bool cModelEditorWindowPhysicsTest::AnimTrack_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpAnimTrackFrame == NULL) return true;
	cVector3f vPos = mpAnimTrackFrame->GetGlobalPosition();
	cVector2f vSize = mpAnimTrackFrame->GetSize();
	float fZ = vPos.z + 0.5f;

	cAnimationState* pSt = GetActiveAnimState();
	float fLen = (pSt && pSt->GetLength() > 0.0001f) ? pSt->GetLength() : 0.0f;
	float fCur = (pSt && fLen > 0.0f) ? cMath::Clamp(pSt->GetTimePosition() / fLen, 0.0f, 1.0f) : 0.0f;

	cColor colTrackBG(0.14f, 0.16f, 0.21f, 1.0f);
	cColor colFill(0.24f, 0.54f, 0.96f, 0.65f);
	if(mpSet && mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme())
	{
		const cGuiSkinThemeColors& tc = mpSet->GetSkin()->GetThemeColors();
		colTrackBG = tc.mBorderSubtle;
		colFill = tc.mAccent;
		colFill.a = 0.65f;
	}

	float fInnerX = vPos.x + 4.0f;
	float fInnerW = cMath::Max(1.0f, vSize.x - 8.0f);
	float fBarY = vPos.y + 8.0f;
	float fBarH = vSize.y - 16.0f;

	// Track rail
	mpSet->DrawGfx(cGui::mpGfxRect, cVector3f(fInnerX, fBarY, fZ), cVector2f(fInnerW, fBarH), colTrackBG);

	if(fLen > 0.0f)
	{
		// Progress fill
		mpSet->DrawGfx(cGui::mpGfxRect, cVector3f(fInnerX, fBarY, fZ + 0.1f), cVector2f(fInnerW * fCur, fBarH), colFill);

		// Draw event ticks & SpecialEventTime from live cModelEditorWorld animation data
		int lModelIdx = FindActiveModelAnimIndex();
		if(lModelIdx >= 0)
		{
			cModelEditorWorld* pWorld = (cModelEditorWorld*)mpEditor->GetEditorWorld();
			cAnimationWrapper& anim = pWorld->GetAnimations()[lModelIdx];

			// Gold marker for SpecialEventTime
			float fSpecT = anim.GetSpecialEventTime();
			if(fSpecT > 0.0001f && fSpecT <= fLen)
			{
				float fSX = fInnerX + fInnerW * (fSpecT / fLen);
				mpSet->DrawGfx(cGui::mpGfxRect, cVector3f(fSX - 1.5f, vPos.y + 2.0f, fZ + 0.25f), cVector2f(3.0f, vSize.y - 4.0f), cColor(1.0f, 0.78f, 0.18f, 1.0f));
			}

			// Event ticks (Cyan = PlaySound, Emerald = Step)
			tAnimEventWrapperVec& vEvs = anim.GetEvents();
			for(size_t i = 0; i < vEvs.size(); ++i)
			{
				float fET = cMath::Clamp(vEvs[i].GetTime() / fLen, 0.0f, 1.0f);
				float fEX = fInnerX + fInnerW * fET;
				cColor colEv = (vEvs[i].GetType() == "Step") ? cColor(0.24f, 0.90f, 0.54f, 1.0f) : cColor(0.22f, 0.86f, 1.0f, 1.0f);
				mpSet->DrawGfx(cGui::mpGfxRect, cVector3f(fEX - 1.0f, vPos.y + 4.0f, fZ + 0.22f), cVector2f(2.0f, vSize.y - 8.0f), colEv);
			}
		}

		// Crisp Playhead handle
		float fPX = fInnerX + fInnerW * fCur;
		mpSet->DrawGfx(cGui::mpGfxRect, cVector3f(fPX - 2.0f, vPos.y + 2.0f, fZ + 0.35f), cVector2f(4.0f, vSize.y - 4.0f), cColor(0.96f, 0.98f, 1.0f, 1.0f));
	}

	return true;
}
kGuiCallbackDeclaredFuncEnd(cModelEditorWindowPhysicsTest, AnimTrack_OnDraw);

//------------------------------------------------------------------------------------

bool cModelEditorWindowPhysicsTest::AnimTrack_MouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal & eGuiMouseButton_Left)
	{
		mbScrubbingAnim = true;
		ScrubToMouseX(aData.mvPos.x);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cModelEditorWindowPhysicsTest, AnimTrack_MouseDown);

//------------------------------------------------------------------------------------

bool cModelEditorWindowPhysicsTest::AnimTrack_MouseMove(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbScrubbingAnim)
	{
		if((aData.mlVal & eGuiMouseButton_Left) == 0)
		{
			mbScrubbingAnim = false;
			return true;
		}
		ScrubToMouseX(aData.mvPos.x);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cModelEditorWindowPhysicsTest, AnimTrack_MouseMove);

//------------------------------------------------------------------------------------

bool cModelEditorWindowPhysicsTest::AnimTrack_MouseUp(iWidget* apWidget, const cGuiMessageData& aData)
{
	mbScrubbingAnim = false;
	return true;
}
kGuiCallbackDeclaredFuncEnd(cModelEditorWindowPhysicsTest, AnimTrack_MouseUp);

//------------------------------------------------------------------------------------

void cModelEditorWindowPhysicsTest::OnChangeSize()
{
	if(mpBGFrame == NULL)
		return;

	LayoutAnimScrubberBar();

	if(mpFB)
		SetEngineViewportPositionAndSize(0, mpFB->GetSize());
	SetGuiViewportPos(cVector3f(2, 98, 0.1f));
	SetGuiViewportSize(cVector2f(cMath::Max(64.0f, mpBGFrame->GetSize().x - 4.0f),
								 cMath::Max(64.0f, mpBGFrame->GetSize().y - 100.0f)));
	UpdateViewport();
}

//------------------------------------------------------------------------------------


//------------------------------------------------------------------------------------

bool cModelEditorWindowPhysicsTest::OnViewportUpdate(const cGuiMessageData& aData)
{
	cInput* pInput = mpEditor->GetEngine()->GetInput();
	mbViewMode = pInput->GetKeyboard()->KeyIsDown(eKey_LeftAlt);
#if defined(__linux__)
	mbViewMode = mbViewMode || pInput->GetKeyboard()->KeyIsDown(eKey_LeftSuper) || pInput->GetKeyboard()->KeyIsDown(eKey_Z);
#endif

	if(mbViewMode && mpSet->GetAttentionWidget()!=mpImgViewport)
	{
		mpPrevAttention = mpSet->GetAttentionWidget();
		mpSet->SetAttentionWidget(mpImgViewport);

		pInput->GetLowLevel()->LockInput(true);
		pInput->GetLowLevel()->RelativeMouse(true);
	}
	else if(mbViewMode==false && mpSet->GetAttentionWidget()==mpImgViewport)
	{
		mpSet->SetAttentionWidget(mpPrevAttention);
		mpPrevAttention = NULL;

		pInput->GetLowLevel()->LockInput(false);
		pInput->GetLowLevel()->RelativeMouse(false);

		mCamera.SetTumbleActive(false);
		mCamera.SetTrackActive(false);
		mCamera.SetZoomActive(false);
	}

	if(mBodyPicker.mpPickedBody)
	{
		//Get pos of start.
		mBodyPicker.mvPos = cMath::MatrixMul(mBodyPicker.mpPickedBody->GetLocalMatrix(), 
			mBodyPicker.mvLocalPos);

		//Get Drag pos
		const cVector3f& vStart = GetUnprojectedStart();
		const cVector3f& vDir = GetUnprojectedDir();
		cVector3f vDragPos =  vStart + vDir*mBodyPicker.mfDist;
		mRenderCallback.mvDragPos = vStart + vDir*mBodyPicker.mfDist;

		//Spring testing:
		cVector3f vForce = (vDragPos - mBodyPicker.mvPos)*20 - 
			(mBodyPicker.mpPickedBody->GetLinearVelocity()*0.4f);


		mBodyPicker.mpPickedBody->AddForceAtPosition(vForce *  mBodyPicker.mpPickedBody->GetMass(),
			mBodyPicker.mvPos);
	}

	/*
	cPhysicsBodyIterator itBodies = mpTestPhysicsWorld->GetBodyIterator();
	while(itBodies.HasNext())
	{
		iPhysicsBody* pBody = itBodies.Next();

		Log("Body %s matrix %s\n", pBody->GetName().c_str(), pBody->GetWorldMatrix().ToFileString().c_str());
	}
	*/

	UpdateAnimScrubberUI();

	return true;
}

//------------------------------------------------------------------------------------

bool cModelEditorWindowPhysicsTest::OnViewportMouseDown(const cGuiMessageData& aData)
{
	cInput* pInput = mpEditor->GetEngine()->GetInput();

	//////////////////////////////////////////
	// Body picking
	if(aData.mlVal & eGuiMouseButton_Left)
	{
		if(mBodyPicker.mpPickedBody==NULL)
		{
			const cVector3f& vStart = GetUnprojectedStart();
			const cVector3f& vDir = GetUnprojectedDir();
			
			cVector3f vEnd = vStart + vDir*100.0f;

			mBodyPicker.Clear();

			mpTestPhysicsWorld->CastRay(&mBodyPicker,vStart,vEnd,true,false,true);

			if(mBodyPicker.mpPickedBody)
			{
				mBodyPicker.mpPickedBody->SetAutoDisable(false);

				mRenderCallback.mvDragPos = mBodyPicker.mvPos;

				cMatrixf mtxInvWorld = cMath::MatrixInverse(mBodyPicker.mpPickedBody->GetLocalMatrix());
				mBodyPicker.mvLocalPos = cMath::MatrixMul(mtxInvWorld, mBodyPicker.mvPos);
			}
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

	if(mbViewMode)
	{
		if(aData.mlVal&eGuiMouseButton_Left)
			mCamera.SetTumbleActive(true);
		if(aData.mlVal&eGuiMouseButton_Middle)
			mCamera.SetTrackActive(true);
		if(aData.mlVal&eGuiMouseButton_Right)
			mCamera.SetZoomActive(true);
	}
	
	return true;
}

//------------------------------------------------------------------------------------

bool cModelEditorWindowPhysicsTest::OnViewportMouseUp(const cGuiMessageData& aData)
{
	cInput* pInput = mpEditor->GetEngine()->GetInput();

	if(aData.mlVal & eGuiMouseButton_Left)
	{
		if(mBodyPicker.mpPickedBody) mBodyPicker.mpPickedBody->SetAutoDisable(true);
		mBodyPicker.Clear();
	}

	pInput->GetLowLevel()->LockInput(false);
	pInput->GetLowLevel()->RelativeMouse(false);

	if(mbViewMode)
	{
		if(aData.mlVal&eGuiMouseButton_Left)
			mCamera.SetTumbleActive(false);
		if(aData.mlVal&eGuiMouseButton_Middle)
			mCamera.SetTrackActive(false);
		if(aData.mlVal&eGuiMouseButton_Right)
			mCamera.SetZoomActive(false);
	}
	
	return true;
}

//------------------------------------------------------------------------------------

bool cModelEditorWindowPhysicsTest::OnViewportKeyPress(const cGuiMessageData& aData)
{

	return true;
}

//------------------------------------------------------------------------------------

bool cModelEditorWindowPhysicsTest::OnViewportKeyRelease(const cGuiMessageData& aData)
{
	return true;
}

//------------------------------------------------------------------------------------
