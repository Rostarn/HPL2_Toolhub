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

#include "ParticleEditorWindowEmitterParams.h"

#include "EntityWrapperParticleEmitter.h"

#include "../common/EditorInput.h"
#include "../common/EditorActionHandler.h"
#include "ParticleEditorWorld.h"
#include "ParticleEditor.h"
#include "ParticleEditorWindowEmitters.h"
#include "../toolhub/ToolhubTheme.h"
#include <cstdio>

namespace
{
	static float EvalRelSizeAt(cEntityWrapperParticleEmitter* apEm, float t)
	{
		if(apEm == NULL) return 1.0f;
		float fStart = apEm->GetStartRelSize();
		float fMid   = apEm->GetMiddleRelSize();
		float fEnd   = apEm->GetEndRelSize();
		float fM0    = cMath::Clamp(apEm->GetMiddleRelSizeTime(), 0.0f, 1.0f);
		float fMLen  = cMath::Clamp(apEm->GetMiddleRelSizeLength(), 0.0f, 1.0f - fM0);
		float fM1    = fM0 + fMLen;

		if(t <= fM0)
		{
			float u = (fM0 > 0.0001f) ? (t / fM0) : 1.0f;
			return fStart + (fMid - fStart) * u;
		}
		if(t <= fM1)
		{
			return fMid;
		}
		float fRem = 1.0f - fM1;
		float u = (fRem > 0.0001f) ? ((t - fM1) / fRem) : 1.0f;
		return fMid + (fEnd - fMid) * u;
	}

	static cColor EvalRelColorAt(cEntityWrapperParticleEmitter* apEm, float t)
	{
		if(apEm == NULL) return cColor(1, 1);
		const cColor& cMin = apEm->GetMinStartColor();
		const cColor& cMax = apEm->GetMaxStartColor();
		cColor cBase((cMin.r + cMax.r) * 0.5f, (cMin.g + cMax.g) * 0.5f,
					 (cMin.b + cMax.b) * 0.5f, (cMin.a + cMax.a) * 0.5f);

		const cColor& cStart = apEm->GetStartRelColor();
		const cColor& cMid   = apEm->GetMiddleRelColor();
		const cColor& cEnd   = apEm->GetEndRelColor();
		float fM0   = cMath::Clamp(apEm->GetMiddleRelColorTime(), 0.0f, 1.0f);
		float fMLen = cMath::Clamp(apEm->GetMiddleRelColorLength(), 0.0f, 1.0f - fM0);
		float fM1   = fM0 + fMLen;

		cColor cRel;
		if(t <= fM0)
		{
			float u = (fM0 > 0.0001f) ? (t / fM0) : 1.0f;
			cRel = cColor(cStart.r + (cMid.r - cStart.r) * u,
						  cStart.g + (cMid.g - cStart.g) * u,
						  cStart.b + (cMid.b - cStart.b) * u,
						  cStart.a + (cMid.a - cStart.a) * u);
		}
		else if(t <= fM1)
		{
			cRel = cMid;
		}
		else
		{
			float fRem = 1.0f - fM1;
			float u = (fRem > 0.0001f) ? ((t - fM1) / fRem) : 1.0f;
			cRel = cColor(cMid.r + (cEnd.r - cMid.r) * u,
						  cMid.g + (cEnd.g - cMid.g) * u,
						  cMid.b + (cEnd.b - cMid.b) * u,
						  cMid.a + (cEnd.a - cMid.a) * u);
		}

		cColor cOut(cMath::Clamp(cBase.r * cRel.r, 0.0f, 1.0f),
					cMath::Clamp(cBase.g * cRel.g, 0.0f, 1.0f),
					cMath::Clamp(cBase.b * cRel.b, 0.0f, 1.0f),
					cMath::Clamp(cBase.a * cRel.a, 0.0f, 1.0f));
		if(apEm->GetMultiplyRGBWithAlpha())
		{
			cOut.r *= cOut.a;
			cOut.g *= cOut.a;
			cOut.b *= cOut.a;
		}
		return cOut;
	}
}


//-------------------------------------------------------------

//////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////

//-------------------------------------------------------------

cParticleEditorWindowEmitterParams::cParticleEditorWindowEmitterParams(iEditorBase* apEditor) : iEditorWindow(apEditor, "Emitter Parameters window")
{
	mpEmitter = NULL;
	mpWEmitters = NULL;
	mpSizeCurveFrame = NULL;
	mpColorGradFrame = NULL;
	mpWhiteGfx = NULL;
	mpCircleGfx = NULL;
}

//-------------------------------------------------------------

cParticleEditorWindowEmitterParams::~cParticleEditorWindowEmitterParams()
{
	if(mpSet && mpSet->GetGui())
	{
		if(mpWhiteGfx) mpSet->GetGui()->DestroyGfx(mpWhiteGfx);
		if(mpCircleGfx) mpSet->GetGui()->DestroyGfx(mpCircleGfx);
	}
	mpWhiteGfx = NULL;
	mpCircleGfx = NULL;
}

//-------------------------------------------------------------

//////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////

//-------------------------------------------------------------

void cParticleEditorWindowEmitterParams::SetCurrentEmitter(cEntityWrapperParticleEmitter* apEmitter)
{
	if(mpEmitter==apEmitter)
		return;

	mpEmitter = apEmitter;
}

//-------------------------------------------------------------

void cParticleEditorWindowEmitterParams::UpdateLayoutForScreenSize()
{
	float fTopY = mpEditor->GetTopOffset() + 123.0f;
	float fAvailH = mpSet->GetVirtualSize().y - fTopY - 4.0f;
	if(fAvailH < 240.0f) fAvailH = 240.0f;
	SetPosition(cVector3f(0, fTopY, 0.1f));
	SetSize(cVector2f(512.0f, fAvailH));
	if(mpTFCategories)
		mpTFCategories->SetSize(cVector2f(502.0f, cMath::Max(180.0f, fAvailH - 10.0f)));
}

//-------------------------------------------------------------

//-------------------------------------------------------------

//////////////////////////////////////////////////////////////
// PROTECTED METHODS
//////////////////////////////////////////////////////////////

//-------------------------------------------------------------

void cParticleEditorWindowEmitterParams::OnInitLayout()
{
	tWStringList lstLabelMinMax;
	lstLabelMinMax.push_back(_W("Min:"));
	lstLabelMinMax.push_back(_W("Max:"));

	tWStringList lstLabelXYZ;
	lstLabelXYZ.push_back(_W("X:"));
	lstLabelXYZ.push_back(_W("Y:"));
	lstLabelXYZ.push_back(_W("Z:"));

	tWStringList lstLabelXY;
	lstLabelXY.push_back(_W("X:"));
	lstLabelXY.push_back(_W("Y:"));

	float fTopY = mpEditor->GetTopOffset() + 123.0f;
	float fAvailH = mpSet->GetVirtualSize().y - fTopY - 4.0f;
	if(fAvailH < 240.0f) fAvailH = 240.0f;
	SetSize(cVector2f(512.0f, fAvailH));
	SetPosition(cVector3f(0, fTopY, 0.1f));

	mpWhiteGfx = mpSet->GetGui()->CreateGfxFilledRect(cColor(1, 1), eGuiMaterial_Alpha);
	if(mpEditor && mpEditor->GetEngine())
		mpCircleGfx = cToolhubTheme::LoadHiDpiIcon(mpEditor->GetEngine(), "ui_shape_circle", cVector2f(10.0f, 10.0f));

	mpTFCategories = mpSet->CreateWidgetTabFrame(cVector3f(5,5,0.1f), GetSize()-cVector2f(10,10), _W(""), mpBGFrame, false, true);
	// Symmetrical 2-row x 5-column studio tab grid so all 10 tabs are always visible at once!
	mpTFCategories->SetTabsPerRow(5);

	const cColor colBlue  (0.36f, 0.68f, 0.98f, 1.0f);
	const cColor colEmr   (0.18f, 0.84f, 0.62f, 1.0f);
	const cColor colAmber (0.96f, 0.68f, 0.20f, 1.0f);
	const cColor colCyan  (0.18f, 0.82f, 0.92f, 1.0f);
	const cColor colRose  (0.94f, 0.42f, 0.64f, 1.0f);
	const cColor colMint  (0.24f, 0.86f, 0.52f, 1.0f);
	const cColor colTeal  (0.16f, 0.78f, 0.82f, 1.0f);
	const cColor colViolet(0.68f, 0.50f, 0.98f, 1.0f);
	const cColor colCrim  (0.92f, 0.34f, 0.36f, 1.0f);
	const cColor colGold  (0.98f, 0.76f, 0.22f, 1.0f);

	const float kFullW = 462.0f;
	const float kLeftX = 10.0f;
	const float kGapY  = 10.0f;
	const float kRowGap = 8.0f;

	cWidgetTab* pTab = NULL;
	cWidgetGroup* pGroup = NULL;
	cVector3f vPos;
	float fGY = 0.0f;

	//////////////////////////////////////////////////////
	// Tab 1: General
	pTab = mpTFCategories->AddTab(_W("General"));
	pTab->SetAccentColor(colBlue);
	{
		// Left Column: Emission & Warmup
		pGroup = mpSet->CreateWidgetGroup(cVector3f(kLeftX, 12.0f, 0.1f), cVector2f(212.0f, 100.0f), _W("Emission"), pTab);
		pGroup->SetAccentColor(colBlue);
		vPos = cVector3f(10.0f, 14.0f, 0.1f);
		mpInpName = CreateInputString(vPos, _W("Name"), "InputName", pGroup, 190.0f);
		vPos.y += mpInpName->GetSize().y + kRowGap;
		mpInpMaxParticles = CreateInputNumber(vPos, _W("Max Particles"), "InputMaxParticles", pGroup, 110.0f, 10.0f);
		mpInpMaxParticles->SetLowerBound(true, 1.0f);
		vPos.y += mpInpMaxParticles->GetSize().y + kRowGap;
		mpInpParticlesPerSec = CreateInputNumber(vPos, _W("Particles / Sec"), "InputParticlesPerSec", pGroup, 110.0f, 1.0f);
		mpInpParticlesPerSec->SetLowerBound(true, 0.0f);
		vPos.y += mpInpParticlesPerSec->GetSize().y + kRowGap;
		mpInpStartTimeOffset = CreateInputNumber(vPos, _W("Start Time Offset (s)"), "InputStartTimeOffset", pGroup, 110.0f, 0.1f);
		mpInpStartTimeOffset->SetLowerBound(true, 0.0f);
		vPos.y += mpInpStartTimeOffset->GetSize().y + 10.0f;
		mpInpRespawn = CreateInputBool(vPos, _W("Respawn Dead Particles"), "InputRespawnDeadParticles", pGroup);
		vPos.y += mpInpRespawn->GetSize().y + 10.0f;
		mpInpWarmUpTime = CreateInputNumber(vPos, _W("Warmup Time (s)"), "InputWarmupTime", pGroup, 110.0f, 0.5f);
		mpInpWarmUpTime->SetLowerBound(true, 0.0f);
		vPos.y += mpInpWarmUpTime->GetSize().y + kRowGap;
		mpInpWarmUpStepsPerSec = CreateInputNumber(vPos, _W("Warmup Steps / Sec"), "InputWarmupSteps", pGroup, 110.0f, 5.0f);
		mpInpWarmUpStepsPerSec->SetLowerBound(true, 1.0f);
		vPos.y += mpInpWarmUpStepsPerSec->GetSize().y + 12.0f;
		pGroup->SetSize(cVector2f(212.0f, vPos.y));

		// Right Column Top: Pause
		fGY = 12.0f;
		pGroup = mpSet->CreateWidgetGroup(cVector3f(232.0f, fGY, 0.1f), cVector2f(240.0f, 100.0f), _W("Pause Timing"), pTab);
		pGroup->SetAccentColor(colViolet);
		vPos = cVector3f(10.0f, 14.0f, 0.1f);
		mpInpLength = CreateInputVec2(vPos, _W("Length (s)"), "InputLength", pGroup, 72.0f, lstLabelMinMax, eEditorInputLayoutStyle_RowLabelOnTop, 0.5f);
		mpInpLength->SetLowerBound(true, 0.0f);
		vPos.y += mpInpLength->GetSize().y + kRowGap;
		mpInpInterval = CreateInputVec2(vPos, _W("Interval (s)"), "InputInterval", pGroup, 72.0f, lstLabelMinMax, eEditorInputLayoutStyle_RowLabelOnTop, 0.5f);
		mpInpInterval->SetLowerBound(true, 0.0f);
		vPos.y += mpInpInterval->GetSize().y + 12.0f;
		pGroup->SetSize(cVector2f(240.0f, vPos.y));
		fGY += vPos.y + kGapY;

		// Right Column Bottom: Transform Offset
		pGroup = mpSet->CreateWidgetGroup(cVector3f(232.0f, fGY, 0.1f), cVector2f(240.0f, 100.0f), _W("Emitter Offset"), pTab);
		pGroup->SetAccentColor(colCyan);
		vPos = cVector3f(10.0f, 14.0f, 0.1f);
		mpInpOffsetPos = CreateInputVec3(vPos, _W("Position (m)"), "InputPosition", pGroup, 56.0f, lstLabelXYZ, eEditorInputLayoutStyle_RowLabelOnTop, 0.1f);
		vPos.y += mpInpOffsetPos->GetSize().y + kRowGap;
		mpInpOffsetAng = CreateInputVec3(vPos, _W("Angles (deg)"), "InputAngles", pGroup, 56.0f, lstLabelXYZ, eEditorInputLayoutStyle_RowLabelOnTop, 5.0f);
		mpInpOffsetAng->SetLowerBound(true, -360.0f);
		mpInpOffsetAng->SetUpperBound(true, 360.0f);
		vPos.y += mpInpOffsetAng->GetSize().y + 12.0f;
		pGroup->SetSize(cVector2f(240.0f, vPos.y));
	}

	//////////////////////////////////////////////////////
	// Tab 2: Start
	pTab = mpTFCategories->AddTab(_W("Start"));
	pTab->SetAccentColor(colEmr);
	{
		fGY = 12.0f;
		pGroup = mpSet->CreateWidgetGroup(cVector3f(kLeftX, fGY, 0.1f), cVector2f(kFullW, 80.0f), _W("Spawn Shape"), pTab);
		pGroup->SetAccentColor(colBlue);
		vPos = cVector3f(10.0f, 14.0f, 0.1f);
		tWStringList lstValues;
		lstValues.push_back(_W("Box"));
		lstValues.push_back(_W("Sphere"));
		mpInpStartType = CreateInputEnum(vPos, _W("Start Type"), "InputStartType", lstValues, pGroup, 160.0f);
		pGroup->SetSize(cVector2f(kFullW, vPos.y + mpInpStartType->GetSize().y + 12.0f));
		fGY += pGroup->GetSize().y + kGapY;

		pGroup = mpSet->CreateWidgetGroup(cVector3f(kLeftX, fGY, 0.1f), cVector2f(kFullW, 100.0f), _W("Box Start Volume"), pTab);
		pGroup->SetAccentColor(colEmr);
		vPos = cVector3f(10.0f, 14.0f, 0.1f);
		mpInpBoxStartMinPos = CreateInputVec3(vPos, _W("Min Position (m)"), "InputMinPosition", pGroup, 54.0f, lstLabelXYZ, eEditorInputLayoutStyle_RowLabelOnTop, 0.1f);
		mpInpBoxStartMaxPos = CreateInputVec3(cVector3f(236.0f, vPos.y, 0.1f), _W("Max Position (m)"), "InputMaxPosition", pGroup, 54.0f, lstLabelXYZ, eEditorInputLayoutStyle_RowLabelOnTop, 0.1f);
		pGroup->SetSize(cVector2f(kFullW, vPos.y + mpInpBoxStartMinPos->GetSize().y + 12.0f));
		fGY += pGroup->GetSize().y + kGapY;

		pGroup = mpSet->CreateWidgetGroup(cVector3f(kLeftX, fGY, 0.1f), cVector2f(kFullW, 140.0f), _W("Sphere Start Volume"), pTab);
		pGroup->SetAccentColor(colCyan);
		vPos = cVector3f(10.0f, 14.0f, 0.1f);
		mpInpSphStartMinAng = CreateInputVec2(vPos, _W("Min Angles (deg)"), "InputMinAngles", pGroup, 76.0f, lstLabelXY, eEditorInputLayoutStyle_RowLabelOnTop, 5.0f);
		mpInpSphStartMinAng->SetLowerBound(true, -360.0f);
		mpInpSphStartMinAng->SetUpperBound(true, 360.0f);
		mpInpSphStartMaxAng = CreateInputVec2(cVector3f(236.0f, vPos.y, 0.1f), _W("Max Angles (deg)"), "InputMaxAngles", pGroup, 76.0f, lstLabelXY, eEditorInputLayoutStyle_RowLabelOnTop, 5.0f);
		mpInpSphStartMaxAng->SetLowerBound(true, -360.0f);
		mpInpSphStartMaxAng->SetUpperBound(true, 360.0f);
		vPos.y += mpInpSphStartMinAng->GetSize().y + kRowGap;
		mpInpSphStartRadius = CreateInputVec2(vPos, _W("Radius (m)"), "InputRadius", pGroup, 76.0f, lstLabelMinMax, eEditorInputLayoutStyle_RowLabelOnTop, 0.1f);
		mpInpSphStartRadius->SetLowerBound(true, 0.0f);
		pGroup->SetSize(cVector2f(kFullW, vPos.y + mpInpSphStartRadius->GetSize().y + 12.0f));
	}

	//////////////////////////////////////////////////////
	// Tab 3: Movement
	pTab = mpTFCategories->AddTab(_W("Movement"));
	pTab->SetAccentColor(colAmber);
	{
		tWStringList lstValues;
		lstValues.push_back(_W("Box"));
		lstValues.push_back(_W("Sphere"));

		fGY = 12.0f;
		// Top row: Left General + Right Gravity (matched height!)
		cWidgetGroup* pGrpGen = mpSet->CreateWidgetGroup(cVector3f(kLeftX, fGY, 0.1f), cVector2f(226.0f, 130.0f), _W("Velocity Mode"), pTab);
		pGrpGen->SetAccentColor(colBlue);
		vPos = cVector3f(10.0f, 14.0f, 0.1f);
		mpInpVelType = CreateInputEnum(vPos, _W("Velocity Type"), "", lstValues, pGrpGen, 96.0f);
		lstValues.clear();
		lstValues.push_back(_W("World"));
		lstValues.push_back(_W("Local"));
		mpInpCoordSys = CreateInputEnum(cVector3f(116.0f, vPos.y, 0.1f), _W("Coord System"), "", lstValues, pGrpGen, 98.0f);
		vPos.y += mpInpVelType->GetSize().y + 14.0f;
		mpInpUseDir = CreateInputBool(vPos, _W("Uses Direction"), "InputUseDir", pGrpGen);
		float fGenH = vPos.y + mpInpUseDir->GetSize().y + 12.0f;

		cWidgetGroup* pGrpGrav = mpSet->CreateWidgetGroup(cVector3f(246.0f, fGY, 0.1f), cVector2f(226.0f, 130.0f), _W("Gravity"), pTab);
		pGrpGrav->SetAccentColor(colAmber);
		vPos = cVector3f(10.0f, 14.0f, 0.1f);
		lstValues.clear();
		lstValues.push_back(_W("None"));
		lstValues.push_back(_W("Vector"));
		lstValues.push_back(_W("Center"));
		mpInpGravType = CreateInputEnum(vPos, _W("Gravity Type"), "", lstValues, pGrpGrav, 120.0f);
		vPos.y += mpInpGravType->GetSize().y + kRowGap;
		mpInpGravAcc = CreateInputVec3(vPos, _W("Acceleration (m/s^2)"), "InputAccel", pGrpGrav, 52.0f, lstLabelXYZ, eEditorInputLayoutStyle_RowLabelOnTop, 0.5f);
		float fGravH = vPos.y + mpInpGravAcc->GetSize().y + 12.0f;

		float fTopRowH = cMath::Max(fGenH, fGravH);
		pGrpGen->SetSize(cVector2f(226.0f, fTopRowH));
		pGrpGrav->SetSize(cVector2f(226.0f, fTopRowH));
		fGY += fTopRowH + kGapY;

		// Box velocity
		pGroup = mpSet->CreateWidgetGroup(cVector3f(kLeftX, fGY, 0.1f), cVector2f(kFullW, 100.0f), _W("Box Velocity"), pTab);
		pGroup->SetAccentColor(colEmr);
		vPos = cVector3f(10.0f, 14.0f, 0.1f);
		mpInpMinVel = CreateInputVec3(vPos, _W("Min Velocity (m/s)"), "InputMinVel", pGroup, 54.0f, lstLabelXYZ, eEditorInputLayoutStyle_RowLabelOnTop, 0.25f);
		mpInpMaxVel = CreateInputVec3(cVector3f(236.0f, vPos.y, 0.1f), _W("Max Velocity (m/s)"), "InputMaxVel", pGroup, 54.0f, lstLabelXYZ, eEditorInputLayoutStyle_RowLabelOnTop, 0.25f);
		pGroup->SetSize(cVector2f(kFullW, vPos.y + mpInpMinVel->GetSize().y + 12.0f));
		fGY += pGroup->GetSize().y + kGapY;

		// Sphere Velocity (2 clean rows so scrub wheels have ample breathing room!)
		pGroup = mpSet->CreateWidgetGroup(cVector3f(kLeftX, fGY, 0.1f), cVector2f(kFullW, 140.0f), _W("Sphere Velocity"), pTab);
		pGroup->SetAccentColor(colCyan);
		vPos = cVector3f(10.0f, 14.0f, 0.1f);
		mpInpSphVelMinAng = CreateInputVec2(vPos, _W("Min Angles (deg)"), "InputSphVelMinAngles", pGroup, 76.0f, lstLabelXY, eEditorInputLayoutStyle_RowLabelOnTop, 5.0f);
		mpInpSphVelMinAng->SetLowerBound(true, -360.0f);
		mpInpSphVelMinAng->SetUpperBound(true, 360.0f);
		mpInpSphVelMaxAng = CreateInputVec2(cVector3f(236.0f, vPos.y, 0.1f), _W("Max Angles (deg)"), "InputSphVelMaxAngles", pGroup, 76.0f, lstLabelXY, eEditorInputLayoutStyle_RowLabelOnTop, 5.0f);
		mpInpSphVelMaxAng->SetLowerBound(true, -360.0f);
		mpInpSphVelMaxAng->SetUpperBound(true, 360.0f);
		vPos.y += mpInpSphVelMinAng->GetSize().y + kRowGap;
		mpInpSphVelSpeed = CreateInputVec2(vPos, _W("Speed (m/s)"), "InputSphVelSpeed", pGroup, 76.0f, lstLabelMinMax, eEditorInputLayoutStyle_RowLabelOnTop, 0.25f);
		pGroup->SetSize(cVector2f(kFullW, vPos.y + mpInpSphVelSpeed->GetSize().y + 12.0f));
		fGY += pGroup->GetSize().y + kGapY;

		// Acceleration & Limits
		pGroup = mpSet->CreateWidgetGroup(cVector3f(kLeftX, fGY, 0.1f), cVector2f(kFullW, 160.0f), _W("Acceleration & Limits"), pTab);
		pGroup->SetAccentColor(colViolet);
		vPos = cVector3f(10.0f, 14.0f, 0.1f);
		mpInpMinAcc = CreateInputVec3(vPos, _W("Min Acceleration (m/s^2)"), "InputMinAccel", pGroup, 54.0f, lstLabelXYZ, eEditorInputLayoutStyle_RowLabelOnTop, 0.25f);
		mpInpMaxAcc = CreateInputVec3(cVector3f(236.0f, vPos.y, 0.1f), _W("Max Acceleration (m/s^2)"), "InputMaxAccel", pGroup, 54.0f, lstLabelXYZ, eEditorInputLayoutStyle_RowLabelOnTop, 0.25f);
		vPos.y += mpInpMinAcc->GetSize().y + kRowGap;
		mpInpSpeedMul = CreateInputVec2(vPos, _W("Speed Multiplier"), "InputSpeedMul", pGroup, 76.0f, lstLabelMinMax, eEditorInputLayoutStyle_RowLabelOnTop, 0.1f);
		mpInpMaxSpeed = CreateInputVec2(cVector3f(236.0f, vPos.y, 0.1f), _W("Maximum Speed"), "InputMaxSpeed", pGroup, 76.0f, lstLabelMinMax, eEditorInputLayoutStyle_RowLabelOnTop, 0.5f);
		mpInpMaxSpeed->SetLowerBound(true, 0.0f);
		pGroup->SetSize(cVector2f(kFullW, vPos.y + mpInpSpeedMul->GetSize().y + 12.0f));
	}

	//////////////////////////////////////////////////////
	// Tab 4: Rendering
	pTab = mpTFCategories->AddTab(_W("Rendering"));
	pTab->SetAccentColor(colCyan);
	{
		tWStringList lstValues;
		fGY = 12.0f;
		pGroup = mpSet->CreateWidgetGroup(cVector3f(kLeftX, fGY, 0.1f), cVector2f(kFullW, 80.0f), _W("Draw Settings"), pTab);
		pGroup->SetAccentColor(colBlue);
		vPos = cVector3f(10.0f, 14.0f, 0.1f);
		lstValues.push_back(_W("Point"));
		lstValues.push_back(_W("Line"));
		lstValues.push_back(_W("Axis"));
		mpInpDrawType = CreateInputEnum(vPos, _W("Draw Type"), "InputDrawType", lstValues, pGroup, 140.0f);
		mpInpMulRGBWithAlpha = CreateInputBool(cVector3f(180.0f, vPos.y + 18.0f, 0.1f), _W("Multiply RGB with Alpha"), "InputMulRGB", pGroup);
		pGroup->SetSize(cVector2f(kFullW, vPos.y + mpInpDrawType->GetSize().y + 12.0f));
		fGY += pGroup->GetSize().y + kGapY;

		pGroup = mpSet->CreateWidgetGroup(cVector3f(kLeftX, fGY, 0.1f), cVector2f(kFullW, 96.0f), _W("Particle Size"), pTab);
		pGroup->SetAccentColor(colEmr);
		vPos = cVector3f(10.0f, 14.0f, 0.1f);
		mpInpMinSize = CreateInputVec2(vPos, _W("Min Size (m)"), "InputMinSize", pGroup, 76.0f, lstLabelXY, eEditorInputLayoutStyle_RowLabelOnTop, 0.05f);
		mpInpMinSize->SetLowerBound(true, 0.0f);
		mpInpMaxSize = CreateInputVec2(cVector3f(236.0f, vPos.y, 0.1f), _W("Max Size (m)"), "InputMaxSize", pGroup, 76.0f, lstLabelXY, eEditorInputLayoutStyle_RowLabelOnTop, 0.05f);
		mpInpMaxSize->SetLowerBound(true, 0.0f);
		pGroup->SetSize(cVector2f(kFullW, vPos.y + mpInpMinSize->GetSize().y + 12.0f));
		fGY += pGroup->GetSize().y + kGapY;

		pGroup = mpSet->CreateWidgetGroup(cVector3f(kLeftX, fGY, 0.1f), cVector2f(kFullW, 180.0f), _W("Size Fading Over Lifetime"), pTab);
		pGroup->SetAccentColor(colAmber);
		vPos = cVector3f(10.0f, 14.0f, 0.1f);
		mpInpStartRelSize = CreateInputNumber(vPos, _W("Start Relative Size"), "InputStartRelSize", pGroup, 130.0f, 0.1f);
		mpInpStartRelSize->SetLowerBound(true, 0.0f);
		mpInpMiddleRelSizeStart = CreateInputNumber(cVector3f(236.0f, vPos.y, 0.1f), _W("Middle Start (0..1)"), "InputMidRelSizeStart", pGroup, 130.0f, 0.05f);
		mpInpMiddleRelSizeStart->SetLowerBound(true, 0.0f);
		mpInpMiddleRelSizeStart->SetUpperBound(true, 1.0f);
		vPos.y += mpInpStartRelSize->GetSize().y + kRowGap;
		mpInpMiddleRelSize = CreateInputNumber(vPos, _W("Middle Relative Size"), "InputMidRelSize", pGroup, 130.0f, 0.1f);
		mpInpMiddleRelSize->SetLowerBound(true, 0.0f);
		mpInpMiddleRelSizeLength = CreateInputNumber(cVector3f(236.0f, vPos.y, 0.1f), _W("Middle Length (0..1)"), "InputMidRelLen", pGroup, 130.0f, 0.05f);
		mpInpMiddleRelSizeLength->SetLowerBound(true, 0.0f);
		mpInpMiddleRelSizeLength->SetUpperBound(true, 1.0f);
		vPos.y += mpInpMiddleRelSize->GetSize().y + kRowGap;
		mpInpEndRelSize = CreateInputNumber(vPos, _W("End Relative Size"), "InputEndRelSize", pGroup, 130.0f, 0.1f);
		mpInpEndRelSize->SetLowerBound(true, 0.0f);
		pGroup->SetSize(cVector2f(kFullW, vPos.y + mpInpEndRelSize->GetSize().y + 12.0f));
		fGY += pGroup->GetSize().y + kGapY;

		// Live Size-over-Lifetime curve preview
		pGroup = mpSet->CreateWidgetGroup(cVector3f(kLeftX, fGY, 0.1f), cVector2f(kFullW, 114.0f), _W("Size Over Lifetime Preview (0% -> 100%)"), pTab);
		pGroup->SetAccentColor(colCyan);
		mpSizeCurveFrame = mpSet->CreateWidgetFrame(cVector3f(8.0f, 16.0f, 0.2f), cVector2f(kFullW - 16.0f, 90.0f), true, pGroup);
		mpSizeCurveFrame->SetDrawBackground(true);
		mpSizeCurveFrame->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(SizeCurve_OnDraw));
	}

	//////////////////////////////////////////////////////
	// Tab 5: Color
	pTab = mpTFCategories->AddTab(_W("Color"));
	pTab->SetAccentColor(colRose);
	{
		fGY = 12.0f;
		pGroup = mpSet->CreateWidgetGroup(cVector3f(kLeftX, fGY, 0.1f), cVector2f(kFullW, 84.0f), _W("Start Color Range"), pTab);
		pGroup->SetAccentColor(colBlue);
		vPos = cVector3f(10.0f, 16.0f, 0.1f);
		mpInpMinCol = CreateInputColorFrame(vPos, _W("Min Color"), "InputMinCol", pGroup);
		mpInpMaxCol = CreateInputColorFrame(cVector3f(236.0f, vPos.y, 0.1f), _W("Max Color"), "InputMaxCol", pGroup);
		pGroup->SetSize(cVector2f(kFullW, vPos.y + mpInpMinCol->GetSize().y + 14.0f));
		fGY += pGroup->GetSize().y + kGapY;

		pGroup = mpSet->CreateWidgetGroup(cVector3f(kLeftX, fGY, 0.1f), cVector2f(kFullW, 180.0f), _W("Color & Alpha Fading"), pTab);
		pGroup->SetAccentColor(colRose);
		vPos = cVector3f(10.0f, 16.0f, 0.1f);
		mpInpStartRelCol = CreateInputColorFrame(vPos, _W("Start Relative Color"), "InputStartRelCol", pGroup);
		mpInpMiddleRelColStart = CreateInputNumber(cVector3f(236.0f, vPos.y - 2.0f, 0.1f), _W("Middle Start (0..1)"), "InputMidRelStart", pGroup, 130.0f, 0.05f);
		mpInpMiddleRelColStart->SetLowerBound(true, 0.0f);
		mpInpMiddleRelColStart->SetUpperBound(true, 1.0f);
		float fStep1 = cMath::Max(mpInpStartRelCol->GetSize().y + 12.0f, mpInpMiddleRelColStart->GetSize().y + 8.0f);
		vPos.y += fStep1;

		mpInpMiddleRelCol = CreateInputColorFrame(vPos, _W("Middle Relative Color"), "InputMidRelCol", pGroup);
		mpInpMiddleRelColLength = CreateInputNumber(cVector3f(236.0f, vPos.y - 2.0f, 0.1f), _W("Middle Length (0..1)"), "InputMidRelLen", pGroup, 130.0f, 0.05f);
		mpInpMiddleRelColLength->SetLowerBound(true, 0.0f);
		mpInpMiddleRelColLength->SetUpperBound(true, 1.0f);
		float fStep2 = cMath::Max(mpInpMiddleRelCol->GetSize().y + 12.0f, mpInpMiddleRelColLength->GetSize().y + 8.0f);
		vPos.y += fStep2;

		mpInpEndRelCol = CreateInputColorFrame(vPos, _W("End Relative Color"), "InputEndRelCol", pGroup);
		pGroup->SetSize(cVector2f(kFullW, vPos.y + mpInpEndRelCol->GetSize().y + 14.0f));
		fGY += pGroup->GetSize().y + kGapY;

		// Live Color & Alpha Gradient over lifetime preview
		pGroup = mpSet->CreateWidgetGroup(cVector3f(kLeftX, fGY, 0.1f), cVector2f(kFullW, 110.0f), _W("Color & Alpha Over Lifetime (0% -> 100%)"), pTab);
		pGroup->SetAccentColor(colAmber);
		mpColorGradFrame = mpSet->CreateWidgetFrame(cVector3f(8.0f, 16.0f, 0.2f), cVector2f(kFullW - 16.0f, 86.0f), true, pGroup);
		mpColorGradFrame->SetDrawBackground(true);
		mpColorGradFrame->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(ColorGrad_OnDraw));
	}

	//////////////////////////////////////////////////////
	// Tab 6: Life
	pTab = mpTFCategories->AddTab(_W("Life"));
	pTab->SetAccentColor(colMint);
	{
		fGY = 12.0f;
		pGroup = mpSet->CreateWidgetGroup(cVector3f(kLeftX, fGY, 0.1f), cVector2f(kFullW, 100.0f), _W("Particle Lifespan"), pTab);
		pGroup->SetAccentColor(colMint);
		vPos = cVector3f(10.0f, 14.0f, 0.1f);
		mpInpLifeSpan = CreateInputVec2(vPos, _W("Life Span (s)"), "InputLifeSpan", pGroup, 96.0f, lstLabelMinMax, eEditorInputLayoutStyle_RowLabelOnTop, 0.25f);
		mpInpLifeSpan->SetLowerBound(true, 0.01f);
		pGroup->SetSize(cVector2f(kFullW, vPos.y + mpInpLifeSpan->GetSize().y + 12.0f));
		fGY += pGroup->GetSize().y + kGapY;

		pGroup = mpSet->CreateWidgetGroup(cVector3f(kLeftX, fGY, 0.1f), cVector2f(kFullW, 100.0f), _W("On Particle Death"), pTab);
		pGroup->SetAccentColor(colCrim);
		vPos = cVector3f(10.0f, 14.0f, 0.1f);
		tWStringList lstValues;
		lstValues.push_back(_W("Age"));
		mpInpDeathType = CreateInputEnum(vPos, _W("Death Trigger"), "", lstValues, pGroup, 130.0f);
		mpInpDeathPS = CreateInputFile(cVector3f(160.0f, vPos.y, 0.1f), _W("Spawn Particle System at Death"), "InputDeathPS", pGroup, 210.0f);
		mpInpDeathPS->SetBrowserType(eEditorResourceType_ParticleSystem);
		float fDH = cMath::Max(mpInpDeathType->GetSize().y, mpInpDeathPS->GetSize().y);
		pGroup->SetSize(cVector2f(kFullW, vPos.y + fDH + 12.0f));
	}

	//////////////////////////////////////////////////////
	// Tab 7: Material
	pTab = mpTFCategories->AddTab(_W("Material"));
	pTab->SetAccentColor(colTeal);
	{
		fGY = 12.0f;
		pGroup = mpSet->CreateWidgetGroup(cVector3f(kLeftX, fGY, 0.1f), cVector2f(kFullW, 140.0f), _W("Material & Flipbook"), pTab);
		pGroup->SetAccentColor(colCyan);
		vPos = cVector3f(10.0f, 14.0f, 0.1f);
		mpInpMaterial = CreateInputFile(vPos, _W("Material File (.mat)"), "InputMatFile", pGroup, 340.0f);
		mpInpMaterial->SetBrowserType(eEditorResourceType_Material);
		mpInpMaterial->SetInitialPath(cString::AddSlashAtEndW(mpEditor->GetMainLookUpDir(eDir_Particles)) + _W("materials"));
		vPos.y += mpInpMaterial->GetSize().y + kRowGap;
		mpInpNumFiles = CreateInputNumber(vPos, _W("Number of Files"), "InputNumFiles", pGroup, 120.0f, 1.0f);
		mpInpNumFiles->SetLowerBound(true, 1.0f);
		mpInpAnimLen = CreateInputNumber(cVector3f(170.0f, vPos.y, 0.1f), _W("Animation Length (s)"), "InputAnimLen", pGroup, 120.0f, 0.25f);
		mpInpAnimLen->SetLowerBound(true, 0.0f);
		pGroup->SetSize(cVector2f(kFullW, vPos.y + mpInpNumFiles->GetSize().y + 12.0f));
		fGY += pGroup->GetSize().y + kGapY;

		pGroup = mpSet->CreateWidgetGroup(cVector3f(kLeftX, fGY, 0.1f), cVector2f(kFullW, 120.0f), _W("Texture Sub-Division (Atlas)"), pTab);
		pGroup->SetAccentColor(colViolet);
		vPos = cVector3f(10.0f, 14.0f, 0.1f);
		mpInpSubDAmount = CreateInputVec2(vPos, _W("Grid Sub-Divisions"), "InpSDAmount", pGroup, 76.0f, lstLabelXY, eEditorInputLayoutStyle_RowLabelOnTop, 1.0f);
		mpInpSubDAmount->SetLowerBound(true, 1.0f);
		tWStringList lstValues;
		lstValues.push_back(_W("Random"));
		lstValues.push_back(_W("Animation"));
		mpInpSubDType = CreateInputEnum(cVector3f(236.0f, vPos.y, 0.1f), _W("Sub-Division Mode"), "", lstValues, pGroup, 150.0f);
		pGroup->SetSize(cVector2f(kFullW, vPos.y + mpInpSubDAmount->GetSize().y + 12.0f));
	}

	//////////////////////////////////////////////////////
	// Tab 8: Rotation
	pTab = mpTFCategories->AddTab(_W("Rotation"));
	pTab->SetAccentColor(colViolet);
	{
		tWStringList lstValues;
		fGY = 12.0f;

		pGroup = mpSet->CreateWidgetGroup(cVector3f(kLeftX, fGY, 0.1f), cVector2f(kFullW, 130.0f), _W("Particle Spinning"), pTab);
		pGroup->SetAccentColor(colViolet);
		vPos = cVector3f(10.0f, 14.0f, 0.1f);
		mpInpUsePartSpin = CreateInputBool(vPos + cVector3f(0, 14.0f, 0), _W("Use Particle Spinning"), "InputUsePartSpin", pGroup);
		lstValues.push_back(_W("Constant"));
		lstValues.push_back(_W("Movement"));
		mpInpSpinType = CreateInputEnum(cVector3f(236.0f, vPos.y, 0.1f), _W("Spin Type"), "InputSpinType", lstValues, pGroup, 150.0f);
		vPos.y += mpInpSpinType->GetSize().y + kRowGap;
		mpInpSpinVelRange = CreateInputVec2(vPos, _W("Spin Velocity Range (rad/s)"), "InputSpinVelRange", pGroup, 84.0f, lstLabelMinMax, eEditorInputLayoutStyle_RowLabelOnTop, 0.5f);
		pGroup->SetSize(cVector2f(kFullW, vPos.y + mpInpSpinVelRange->GetSize().y + 12.0f));
		fGY += pGroup->GetSize().y + kGapY;

		pGroup = mpSet->CreateWidgetGroup(cVector3f(kLeftX, fGY, 0.1f), cVector2f(kFullW, 140.0f), _W("Orbital Revolution"), pTab);
		pGroup->SetAccentColor(colCyan);
		vPos = cVector3f(10.0f, 14.0f, 0.1f);
		mpInpUseRev = CreateInputBool(vPos, _W("Use Revolution"), "InputUseRev", pGroup);
		vPos.y += mpInpUseRev->GetSize().y + 10.0f;
		mpInpMinRevVel = CreateInputVec3(vPos, _W("Min Revolution Velocity"), "InputMinRevVel", pGroup, 54.0f, lstLabelXYZ, eEditorInputLayoutStyle_RowLabelOnTop, 0.5f);
		mpInpMaxRevVel = CreateInputVec3(cVector3f(236.0f, vPos.y, 0.1f), _W("Max Revolution Velocity"), "InputMaxRevVel", pGroup, 54.0f, lstLabelXYZ, eEditorInputLayoutStyle_RowLabelOnTop, 0.5f);
		pGroup->SetSize(cVector2f(kFullW, vPos.y + mpInpMinRevVel->GetSize().y + 12.0f));
	}

	//////////////////////////////////////////////////////
	// Tab 9: Collision
	pTab = mpTFCategories->AddTab(_W("Collision"));
	pTab->SetAccentColor(colCrim);
	{
		fGY = 12.0f;
		pGroup = mpSet->CreateWidgetGroup(cVector3f(kLeftX, fGY, 0.1f), cVector2f(kFullW, 160.0f), _W("World Collisions"), pTab);
		pGroup->SetAccentColor(colCrim);
		vPos = cVector3f(10.0f, 14.0f, 0.1f);
		mpInpUseCollision = CreateInputBool(vPos + cVector3f(0.0f, 18.0f, 0.0f), _W("Enable Collisions"), "InputUseCollisions", pGroup);
		mpInpUpdateRate = CreateInputNumber(cVector3f(236.0f, vPos.y, 0.1f), _W("Update Rate (Hz)"), "InputUpdRate", pGroup, 120.0f, 1.0f);
		mpInpUpdateRate->SetLowerBound(true, 1.0f);
		vPos.y += mpInpUpdateRate->GetSize().y + 12.0f;

		mpInpMaxCollisions = CreateInputVec2(vPos, _W("Max Collisions"), "InputCol", pGroup, 76.0f, lstLabelMinMax, eEditorInputLayoutStyle_RowLabelOnTop, 1.0f);
		mpInpMaxCollisions->SetLowerBound(true, 0.0f);
		mpInpBounceAmount = CreateInputVec2(cVector3f(236.0f, vPos.y, 0.1f), _W("Bounce Amount (0..1)"), "InputBounce", pGroup, 76.0f, lstLabelMinMax, eEditorInputLayoutStyle_RowLabelOnTop, 0.05f);
		mpInpBounceAmount->SetLowerBound(true, 0.0f);
		mpInpBounceAmount->SetUpperBound(true, 1.0f);
		pGroup->SetSize(cVector2f(kFullW, vPos.y + mpInpMaxCollisions->GetSize().y + 12.0f));
	}

	//////////////////////////////////////////////////////
	// Tab 10: Presets (moved out of header into its own spacious VFX gallery tab!)
	pTab = mpTFCategories->AddTab(_W("Presets"));
	pTab->SetAccentColor(colGold);
	{
		cWidgetGroup* pHdr = mpSet->CreateWidgetGroup(cVector3f(kLeftX, 12.0f, 0.1f), cVector2f(kFullW, 52.0f), _W("Quick VFX Presets"), pTab);
		pHdr->SetAccentColor(colGold);
		cWidgetLabel* pTip = mpSet->CreateWidgetLabel(cVector3f(10.0f, 18.0f, 0.1f), cVector2f(kFullW - 20.0f, 24.0f),
			_W("Click any Amnesia VFX preset to load ready-to-tweak emitters into the live preview."), pHdr);
		pTip->SetDefaultFontSize(cVector2f(11.0f));
		pTip->SetWordWrap(true);

		static const wchar_t* kPresetDesc[] = {
			L"3-layer core flame, rising sparks & warm smoke",
			L"Gentle drifting ambient dust specks",
			L"Soft billowing vapor & steam plume",
			L"High-speed bouncing metallic sparks",
			L"Gravity-driven rain & dripping water",
			L"Swirling dark horror smoke tendrils"
		};
		static const cColor kPresetColors[] = {
			cColor(0.98f, 0.56f, 0.16f, 1.0f),
			cColor(0.92f, 0.80f, 0.36f, 1.0f),
			cColor(0.36f, 0.78f, 0.94f, 1.0f),
			cColor(0.98f, 0.74f, 0.18f, 1.0f),
			cColor(0.30f, 0.66f, 0.98f, 1.0f),
			cColor(0.68f, 0.44f, 0.98f, 1.0f)
		};

		cEngine* pEng = mpEditor ? mpEditor->GetEngine() : NULL;
		int lCount = cParticleEditorWorld::GetPresetCount();
		const float kCardW = 226.0f;
		const float kCardH = 82.0f;
		const float kCardGapX = 10.0f;
		const float kCardGapY = 10.0f;
		const float kStartY = 74.0f;

		for(int i = 0; i < lCount; ++i)
		{
			int lRow = i / 2;
			int lCol = i % 2;
			float fCX = kLeftX + (float)lCol * (kCardW + kCardGapX);
			float fCY = kStartY + (float)lRow * (kCardH + kCardGapY);
			cColor colP = (i < 6) ? kPresetColors[i] : colGold;

			cWidgetGroup* pCard = mpSet->CreateWidgetGroup(cVector3f(fCX, fCY, 0.1f), cVector2f(kCardW, kCardH), cParticleEditorWorld::GetPresetName(i), pTab);
			pCard->SetAccentColor(colP);

			if(i < 6)
			{
				cWidgetLabel* pSub = mpSet->CreateWidgetLabel(cVector3f(10.0f, 16.0f, 0.1f), cVector2f(kCardW - 20.0f, 26.0f), kPresetDesc[i], pCard);
				pSub->SetDefaultFontSize(cVector2f(10.5f));
				pSub->SetWordWrap(true);
			}

			cWidgetButton* pBtn = mpSet->CreateWidgetButton(cVector3f(10.0f, 47.0f, 0.2f), cVector2f(kCardW - 20.0f, 26.0f), _W("Load Preset"), pCard);
			pBtn->SetAccentColor(colP);
			pBtn->SetDefaultFontSize(cVector2f(11.5f));
			pBtn->SetUserValue(i);
			if(pEng)
			{
				if(cGuiGfxElement* pWand = cToolhubTheme::LoadHiDpiIcon(pEng, "ui_wand", cVector2f(13.0f, 13.0f)))
					pBtn->SetImage(pWand, true);
			}
			pBtn->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(PresetButton_OnPressed));
		}
	}
}

//-------------------------------------------------------------

bool cParticleEditorWindowEmitterParams::PresetButton_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == NULL || mpEditor == NULL) return true;
	int lPreset = apWidget->GetUserValue();
	cParticleEditorWorld* pWorld = (cParticleEditorWorld*)mpEditor->GetEditorWorld();
	if(pWorld)
	{
		SetCurrentEmitter(NULL);
		if(mpEditor->GetActionHandler())
			mpEditor->GetActionHandler()->Reset();
		pWorld->LoadPreset(lPreset);
		pWorld->IncModifications();
		((cParticleEditor*)mpEditor)->SyncViewportToolbar();
		if(mpWEmitters)
			mpWEmitters->OnPresetLoaded();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cParticleEditorWindowEmitterParams, PresetButton_OnPressed);

//-------------------------------------------------------------

bool cParticleEditorWindowEmitterParams::SizeCurve_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpWhiteGfx == NULL || mpSizeCurveFrame == NULL) return true;
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	cVector3f vPos = mpSizeCurveFrame->GetGlobalPosition();
	cVector2f vSz  = mpSizeCurveFrame->GetSize();
	float fZ = vPos.z + 0.15f;

	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vPos.x, vPos.y, fZ), vSz, pal.mCodeBG);

	if(mpEmitter == NULL) return true;

	float fPadL = 10.0f, fPadR = 10.0f, fPadT = 10.0f, fPadB = 18.0f;
	float fPlotX = vPos.x + fPadL;
	float fPlotY = vPos.y + fPadT;
	float fPlotW = cMath::Max(20.0f, vSz.x - fPadL - fPadR);
	float fPlotH = cMath::Max(20.0f, vSz.y - fPadT - fPadB);

	// Vertical grid lines at 0%, 25%, 50%, 75%, 100%
	for(int g = 0; g <= 4; ++g)
	{
		float gx = fPlotX + fPlotW * ((float)g / 4.0f);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(gx, fPlotY, fZ + 0.02f), cVector2f(1.0f, fPlotH), cColor(1, 1, 1, 0.08f));
	}
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fPlotX, fPlotY + fPlotH, fZ + 0.02f), cVector2f(fPlotW, 1.0f), cColor(1, 1, 1, 0.18f));

	float fMaxVal = cMath::Max(1.0f, cMath::Max(mpEmitter->GetStartRelSize(),
					cMath::Max(mpEmitter->GetMiddleRelSize(), mpEmitter->GetEndRelSize()))) * 1.15f;

	// Reference 1.0x line
	float fOneY = fPlotY + fPlotH - (1.0f / fMaxVal) * fPlotH;
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fPlotX, fOneY, fZ + 0.03f), cVector2f(fPlotW, 1.0f), cColor(1, 1, 1, 0.16f));

	// Draw filled translucent curve + crisp bright curve line
	const int kCols = 72;
	float fColW = fPlotW / (float)kCols;
	cColor colFill(pal.mAccent.r, pal.mAccent.g, pal.mAccent.b, 0.24f);
	cColor colLine = pal.mAccentBright;
	cGuiGfxElement* pDot = mpCircleGfx ? mpCircleGfx : mpWhiteGfx;

	for(int i = 0; i < kCols; ++i)
	{
		float t = ((float)i + 0.5f) / (float)kCols;
		float v = cMath::Clamp(EvalRelSizeAt(mpEmitter, t), 0.0f, fMaxVal);
		float h = (v / fMaxVal) * fPlotH;
		float cx = fPlotX + (float)i * fColW;
		float cy = fPlotY + fPlotH - h;
		if(h > 0.5f)
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(cx, cy, fZ + 0.04f), cVector2f(fColW + 0.5f, h), colFill);
		mpSet->DrawGfx(pDot, cVector3f(cx + fColW * 0.5f - 1.5f, cy - 1.5f, fZ + 0.06f), cVector2f(3.0f, 3.0f), colLine);
	}

	// Highlight keyframe knots (Start, Mid Start, Mid End, End)
	float fM0 = cMath::Clamp(mpEmitter->GetMiddleRelSizeTime(), 0.0f, 1.0f);
	float fM1 = cMath::Clamp(fM0 + mpEmitter->GetMiddleRelSizeLength(), fM0, 1.0f);
	float fKeys[4] = { 0.0f, fM0, fM1, 1.0f };
	for(int k = 0; k < 4; ++k)
	{
		float v = cMath::Clamp(EvalRelSizeAt(mpEmitter, fKeys[k]), 0.0f, fMaxVal);
		float kx = fPlotX + fKeys[k] * fPlotW;
		float ky = fPlotY + fPlotH - (v / fMaxVal) * fPlotH;
		mpSet->DrawGfx(pDot, cVector3f(kx - 4.0f, ky - 4.0f, fZ + 0.08f), cVector2f(8.0f, 8.0f), cColor(1, 1, 1, 0.96f));
		mpSet->DrawGfx(pDot, cVector3f(kx - 2.5f, ky - 2.5f, fZ + 0.09f), cVector2f(5.0f, 5.0f), pal.mAccent);
	}

	iFontData* pFont = (mpSet->GetSkin() && mpSet->GetSkin()->GetFont(eGuiSkinFont_Default))
					 ? mpSet->GetSkin()->GetFont(eGuiSkinFont_Default)->mpFont : NULL;
	if(pFont)
	{
		mpSet->DrawFont(_W("0%"), pFont, cVector3f(fPlotX, fPlotY + fPlotH + 3.0f, fZ + 0.1f), cVector2f(10, 10), pal.mTextMuted, eFontAlign_Left);
		mpSet->DrawFont(_W("50%"), pFont, cVector3f(fPlotX + fPlotW * 0.5f, fPlotY + fPlotH + 3.0f, fZ + 0.1f), cVector2f(10, 10), pal.mTextMuted, eFontAlign_Center);
		mpSet->DrawFont(_W("100%"), pFont, cVector3f(fPlotX + fPlotW, fPlotY + fPlotH + 3.0f, fZ + 0.1f), cVector2f(10, 10), pal.mTextMuted, eFontAlign_Right);
		char buf[48];
		snprintf(buf, sizeof(buf), "Peak: %.2fx", fMaxVal / 1.15f);
		mpSet->DrawFont(cString::To16Char(buf), pFont, cVector3f(fPlotX + fPlotW - 2.0f, fPlotY + 1.0f, fZ + 0.1f), cVector2f(10, 10), pal.mAccentBright, eFontAlign_Right);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cParticleEditorWindowEmitterParams, SizeCurve_OnDraw);

//-------------------------------------------------------------

bool cParticleEditorWindowEmitterParams::ColorGrad_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpWhiteGfx == NULL || mpColorGradFrame == NULL) return true;
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	cVector3f vPos = mpColorGradFrame->GetGlobalPosition();
	cVector2f vSz  = mpColorGradFrame->GetSize();
	float fZ = vPos.z + 0.15f;

	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vPos.x, vPos.y, fZ), vSz, pal.mCodeBG);
	if(mpEmitter == NULL) return true;

	float fPadX = 8.0f, fPadT = 8.0f, fPadB = 18.0f;
	float fBarX = vPos.x + fPadX;
	float fBarY = vPos.y + fPadT;
	float fBarW = cMath::Max(20.0f, vSz.x - fPadX * 2.0f);
	float fBarH = cMath::Max(20.0f, vSz.y - fPadT - fPadB);
	float fAlphaH = fBarH * 0.66f;
	float fRgbH   = fBarH - fAlphaH;

	// Checkerboard behind RGBA preview band so transparency is crystal clear
	const float kChk = 8.0f;
	int lCols = (int)(fBarW / kChk) + 1;
	int lRows = (int)(fAlphaH / kChk) + 1;
	for(int r = 0; r < lRows; ++r)
	{
		for(int c = 0; c < lCols; ++c)
		{
			float cx = fBarX + c * kChk;
			float cy = fBarY + r * kChk;
			float cw = cMath::Min(kChk, (fBarX + fBarW) - cx);
			float ch = cMath::Min(kChk, (fBarY + fAlphaH) - cy);
			if(cw <= 0 || ch <= 0) continue;
			bool bLight = ((r + c) % 2) == 0;
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(cx, cy, fZ + 0.02f), cVector2f(cw, ch),
				bLight ? cColor(0.30f, 0.32f, 0.36f, 1.0f) : cColor(0.16f, 0.18f, 0.21f, 1.0f));
		}
	}

	// Draw 72 smooth gradient slices (top = RGBA over checkerboard, bottom = pure RGB)
	const int kSteps = 72;
	float fStepW = fBarW / (float)kSteps;
	for(int i = 0; i < kSteps; ++i)
	{
		float t = ((float)i + 0.5f) / (float)kSteps;
		cColor col = EvalRelColorAt(mpEmitter, t);
		float sx = fBarX + (float)i * fStepW;
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(sx, fBarY, fZ + 0.04f), cVector2f(fStepW + 0.5f, fAlphaH), col);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(sx, fBarY + fAlphaH, fZ + 0.04f), cVector2f(fStepW + 0.5f, fRgbH),
			cColor(col.r, col.g, col.b, 1.0f));
	}

	// Subtle divider & Middle Start/End vertical markers
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fBarX, fBarY + fAlphaH, fZ + 0.06f), cVector2f(fBarW, 1.0f), cColor(0, 0, 0, 0.45f));
	float fM0 = cMath::Clamp(mpEmitter->GetMiddleRelColorTime(), 0.0f, 1.0f);
	float fM1 = cMath::Clamp(fM0 + mpEmitter->GetMiddleRelColorLength(), fM0, 1.0f);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fBarX + fM0 * fBarW, fBarY, fZ + 0.07f), cVector2f(1.5f, fBarH), cColor(1, 1, 1, 0.72f));
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fBarX + fM1 * fBarW, fBarY, fZ + 0.07f), cVector2f(1.5f, fBarH), cColor(1, 1, 1, 0.72f));

	iFontData* pFont = (mpSet->GetSkin() && mpSet->GetSkin()->GetFont(eGuiSkinFont_Default))
					 ? mpSet->GetSkin()->GetFont(eGuiSkinFont_Default)->mpFont : NULL;
	if(pFont)
	{
		mpSet->DrawFont(_W("0% (Start)"), pFont, cVector3f(fBarX, fBarY + fBarH + 3.0f, fZ + 0.1f), cVector2f(10, 10), pal.mTextMuted, eFontAlign_Left);
		mpSet->DrawFont(_W("Top: RGBA  |  Bottom: RGB"), pFont, cVector3f(fBarX + fBarW * 0.5f, fBarY + fBarH + 3.0f, fZ + 0.1f), cVector2f(10, 10), pal.mTextMuted, eFontAlign_Center);
		mpSet->DrawFont(_W("100% (End)"), pFont, cVector3f(fBarX + fBarW, fBarY + fBarH + 3.0f, fZ + 0.1f), cVector2f(10, 10), pal.mTextMuted, eFontAlign_Right);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cParticleEditorWindowEmitterParams, ColorGrad_OnDraw);

//-------------------------------------------------------------

void cParticleEditorWindowEmitterParams::OnUpdate(float afTimeStep)
{
	if(mpEmitter==NULL)
		return;

	///////////////////////////////////////////////////////////////////////
	// Tab General - Group General
	mpInpName->SetValue(cString::To16Char(mpEmitter->GetName()),false);
	mpInpMaxParticles->SetValue((float)mpEmitter->GetMaxParticleNum(),false);
	mpInpParticlesPerSec->SetValue(mpEmitter->GetParticlesPerSecond(), false);
	mpInpStartTimeOffset->SetValue(mpEmitter->GetStartTimeOffset(), false);
	mpInpRespawn->SetValue(mpEmitter->GetRespawn(), false);
	mpInpWarmUpTime->SetValue(mpEmitter->GetWarmUpTime(),false);
	mpInpWarmUpStepsPerSec->SetValue((float)mpEmitter->GetWarmUpStepsPerSec(), false);

	///////////////////////////////////////////////////////////////////////
	// Tab General - Group Pause	
	mpInpLength->SetValue(cVector2f(mpEmitter->GetMinPauseLength(), mpEmitter->GetMaxPauseLength()), false);
	mpInpInterval->SetValue(cVector2f(mpEmitter->GetMinPauseInterval(), mpEmitter->GetMaxPauseInterval()), false);

	///////////////////////////////////////////////////////////////////////
	// Tab General - Group Offset
	mpInpOffsetPos->SetValue(mpEmitter->GetPosOffset(),false);
	mpInpOffsetAng->SetValue(mpEmitter->GetAngleOffset(), false);

	///////////////////////////////////////////////////////////////////////
	// Tab Start - Group General
	mpInpStartType->SetValue(mpEmitter->GetStartPosType(), false);

	///////////////////////////////////////////////////////////////////////
	// Tab Start - Group Box Start
	mpInpBoxStartMinPos->SetValue(mpEmitter->GetMinStartPos(), false);
	mpInpBoxStartMaxPos->SetValue(mpEmitter->GetMaxStartPos(), false);
	
	///////////////////////////////////////////////////////////////////////
	// Tab Start - Group Sphere Start
	mpInpSphStartMinAng->SetValue(mpEmitter->GetMinStartAngles(), false);
	mpInpSphStartMaxAng->SetValue(mpEmitter->GetMaxStartAngles(), false);
	mpInpSphStartRadius->SetValue(cVector2f(mpEmitter->GetMinStartRadius(),mpEmitter->GetMaxStartRadius()), false);

	///////////////////////////////////////////////////////////////////////
	// Tab Movement - Group General
	mpInpVelType->SetValue(mpEmitter->GetStartVelType(), false);
	mpInpCoordSys->SetValue(mpEmitter->GetCoordSystem(), false);
	mpInpUseDir->SetValue(mpEmitter->GetUsesDirection(), false);

	///////////////////////////////////////////////////////////////////////
	// Tab Movement - Group Gravity
	mpInpGravType->SetValue(mpEmitter->GetGravityType(), false);
	mpInpGravAcc->SetValue(mpEmitter->GetGravityAcc(), false);
	
	///////////////////////////////////////////////////////////////////////
	// Tab Movement - Group Box Vel
	mpInpMinVel->SetValue(mpEmitter->GetMinStartVel(), false);
	mpInpMaxVel->SetValue(mpEmitter->GetMaxStartVel(), false);
	
	///////////////////////////////////////////////////////////////////////
	// Tab Movement - Group Sphere Vel
	mpInpSphVelMinAng->SetValue(mpEmitter->GetMinStartVelAngles(), false);
	mpInpSphVelMaxAng->SetValue(mpEmitter->GetMaxStartVelAngles(), false);
	mpInpSphVelSpeed->SetValue(cVector2f(mpEmitter->GetMinStartVelSpeed(), mpEmitter->GetMaxStartVelSpeed()), false);
    
	///////////////////////////////////////////////////////////////////////
	// Tab Movement - Group Acceleration
	mpInpMinAcc->SetValue(mpEmitter->GetMinStartAcc(), false);
	mpInpMaxAcc->SetValue(mpEmitter->GetMaxStartAcc(), false);
	mpInpSpeedMul->SetValue(cVector2f(mpEmitter->GetMinSpeedMultiply(), mpEmitter->GetMaxSpeedMultiply()), false);
	mpInpMaxSpeed->SetValue(cVector2f(mpEmitter->GetMinVelMaximum(), mpEmitter->GetMaxVelMaximum()),false);


	///////////////////////////////////////////////////////////////////////
	// Tab Rendering - Group General
	mpInpDrawType->SetValue(mpEmitter->GetDrawType(),false);
	mpInpMulRGBWithAlpha->SetValue(mpEmitter->GetMultiplyRGBWithAlpha(),false);

	///////////////////////////////////////////////////////////////////////
	// Tab Rendering - Group Size
	mpInpMinSize->SetValue(mpEmitter->GetMinStartSize(), false);
	mpInpMaxSize->SetValue(mpEmitter->GetMaxStartSize(), false);

	///////////////////////////////////////////////////////////////////////
	// Tab Rendering - Group Size Fading
	mpInpStartRelSize->SetValue(mpEmitter->GetStartRelSize(), false);
	mpInpMiddleRelSizeStart->SetValue(mpEmitter->GetMiddleRelSizeTime(), false);
	mpInpMiddleRelSize->SetValue(mpEmitter->GetMiddleRelSize(), false);
	mpInpMiddleRelSizeLength->SetValue(mpEmitter->GetMiddleRelSizeLength(), false);
	mpInpEndRelSize->SetValue(mpEmitter->GetEndRelSize(), false);

	///////////////////////////////////////////////////////////////////////
	// Tab Color - Group General
	mpInpMinCol->SetValue(mpEmitter->GetMinStartColor(), false);
	mpInpMaxCol->SetValue(mpEmitter->GetMaxStartColor(), false);

	///////////////////////////////////////////////////////////////////////
	// Tab Color - Group Fading
	mpInpStartRelCol->SetValue(mpEmitter->GetStartRelColor(), false);
	mpInpMiddleRelColStart->SetValue(mpEmitter->GetMiddleRelColorTime(), false);
	mpInpMiddleRelCol->SetValue(mpEmitter->GetMiddleRelColor(), false);
	mpInpMiddleRelColLength->SetValue(mpEmitter->GetMiddleRelColorLength(),false);
	mpInpEndRelCol->SetValue(mpEmitter->GetEndRelColor(), false);

	///////////////////////////////////////////////////////////////////////
	// Tab Life - Group Life
	mpInpLifeSpan->SetValue(cVector2f(mpEmitter->GetMinLifeSpan(), mpEmitter->GetMaxLifeSpan()), false);

	///////////////////////////////////////////////////////////////////////
	// Tab Life - Group Death
	mpInpDeathType->SetValue(mpEmitter->GetDeathType(), false);
	mpInpDeathPS->SetValue(cString::To16Char(mpEmitter->GetDeathPS()), false);

	///////////////////////////////////////////////////////////////////////
	// Tab Life - Group Life
	mpInpLifeSpan->SetValue(cVector2f(mpEmitter->GetMinLifeSpan(), mpEmitter->GetMaxLifeSpan()), false);

	///////////////////////////////////////////////////////////////////////
	// Tab Life - Group Death
	mpInpDeathType->SetValue(mpEmitter->GetDeathType(), false);
	mpInpDeathPS->SetValue(cString::To16Char(mpEmitter->GetDeathPS()), false);

	///////////////////////////////////////////////////////////////////////
	// Tab Material - Group Material
	mpInpMaterial->SetValue(cString::To16Char(mpEmitter->GetMaterial()), false);
	mpInpNumFiles->SetValue((float)mpEmitter->GetNumFiles(), false);
	mpInpAnimLen->SetValue(mpEmitter->GetAnimLength(), false);

	///////////////////////////////////////////////////////////////////////
	// Tab Material - Group Sub Division
	mpInpSubDAmount->SetValue(mpEmitter->GetSubDivAmount(), false);
	mpInpSubDType->SetValue(mpEmitter->GetSubDivisionType(), false);

	///////////////////////////////////////////////////////////////////////
	// Tab Rotation - Group General
	mpInpUsePartSpin->SetValue(mpEmitter->GetUsePartSpin(), false);
	mpInpSpinType->SetValue(mpEmitter->GetPartSpinType(), false);
	mpInpSpinVelRange->SetValue(cVector2f(mpEmitter->GetMinSpinRange(), mpEmitter->GetMaxSpinRange()), false);
	mpInpUseRev->SetValue(mpEmitter->GetUseRevolution(), false);
	mpInpMinRevVel->SetValue(mpEmitter->GetMinRevVel(), false);
	mpInpMaxRevVel->SetValue(mpEmitter->GetMaxRevVel(), false);

	///////////////////////////////////////////////////////////////////////
	// Tab Collision - Group General
	mpInpUseCollision->SetValue(mpEmitter->GetCollides(), false);
	mpInpUpdateRate->SetValue((float)mpEmitter->GetCollisionUpdateRate(), false);
	mpInpMaxCollisions->SetValue(cVector2f(mpEmitter->GetMinCollisionMax(), mpEmitter->GetMaxCollisionMax()), false);
	mpInpBounceAmount->SetValue(cVector2f(mpEmitter->GetMinBounceAmount(), mpEmitter->GetMaxBounceAmount()), false);
	
}

//-------------------------------------------------------------


bool cParticleEditorWindowEmitterParams::WindowSpecificInputCallback(iEditorInput* apInput)
{
	if(mpEmitter==NULL) return false;

	///////////////////////////////////////////////////////////////////////
	// Tab General - Group General
	if(apInput==mpInpName)
	{
		mpEmitter->SetName(cString::To8Char(apInput->GetValue()));
		((cParticleEditorWorld*)mpEditor->GetEditorWorld())->SetEmittersUpdated(true);
	}

	else if(apInput==mpInpMaxParticles)
		mpEmitter->SetMaxParticleNum((int)mpInpMaxParticles->GetValue());

	else if(apInput==mpInpParticlesPerSec)
		mpEmitter->SetParticlesPerSecond(mpInpParticlesPerSec->GetValue());

	else if(apInput==mpInpStartTimeOffset)
		mpEmitter->SetStartTimeOffset(mpInpStartTimeOffset->GetValue());

	else if(apInput==mpInpRespawn)
		mpEmitter->SetRespawn(mpInpRespawn->GetValue());

	else if(apInput==mpInpWarmUpTime)
		mpEmitter->SetWarmUpTime(mpInpWarmUpTime->GetValue());

	else if(apInput==mpInpWarmUpStepsPerSec)
		mpEmitter->SetWarmUpStepsPerSec((int)mpInpWarmUpStepsPerSec->GetValue());

	else if(apInput==mpInpLength)
	{
		mpEmitter->SetMinPauseLength(mpInpLength->GetValue().x);
		mpEmitter->SetMaxPauseLength(mpInpLength->GetValue().y);
	}

	else if(apInput==mpInpInterval)
	{
		mpEmitter->SetMinPauseInterval(mpInpInterval->GetValue().x);
		mpEmitter->SetMaxPauseInterval(mpInpInterval->GetValue().y);
	}

	else if(apInput==this->mpInpOffsetPos)
	{
		mpEmitter->SetPosOffset(mpInpOffsetPos->GetValue());
	}

	else if(apInput==mpInpOffsetAng)
		mpEmitter->SetAngleOffset(mpInpOffsetAng->GetValue());


	///////////////////////////////////////////////////////////////////////
	// Tab Rendering
	// General 
	else if(apInput==mpInpDrawType)
		mpEmitter->SetDrawType((eEditorParticleEmitterType)mpInpDrawType->GetValue());

	else if(apInput==mpInpMulRGBWithAlpha)
		mpEmitter->SetMultiplyRGBWithAlpha(mpInpMulRGBWithAlpha->GetValue());

	// Size
	else if(apInput==mpInpMinSize)
		mpEmitter->SetMinStartSize(mpInpMinSize->GetValue());
	else if(apInput==mpInpMaxSize)
		mpEmitter->SetMaxStartSize(mpInpMaxSize->GetValue());

	// Size fading
	else if(apInput==mpInpStartRelSize)
		mpEmitter->SetStartRelSize(mpInpStartRelSize->GetValue());

	else if(apInput==mpInpMiddleRelSizeStart)
		mpEmitter->SetMiddleRelSizeTime(mpInpMiddleRelSizeStart->GetValue());

	else if(apInput==mpInpMiddleRelSize)
		mpEmitter->SetMiddleRelSize(mpInpMiddleRelSize->GetValue());

	else if(apInput==this->mpInpMiddleRelSizeLength)
		mpEmitter->SetMiddleRelSizeLength(mpInpMiddleRelSizeLength->GetValue());

	else if(apInput==mpInpEndRelSize)
		mpEmitter->SetEndRelSize(mpInpEndRelSize->GetValue());

	///////////////////////////////////////////////////////////////////////
	// Tab Collision - Group Pause
	else if(apInput==mpInpUseCollision)
		mpEmitter->SetCollides(mpInpUseCollision->GetValue());

	else if(apInput==mpInpUpdateRate)
		mpEmitter->SetCollisionUpdateRate((int)mpInpUpdateRate->GetValue());

	else if(apInput==mpInpMaxCollisions)
	{
		cVector2f vTemp = mpInpMaxCollisions->GetValue();
		mpEmitter->SetMinCollisionMax(vTemp.x);
		mpEmitter->SetMaxCollisionMax(vTemp.y);
	}

	else if(apInput==mpInpBounceAmount)
	{
		cVector2f vTemp = mpInpBounceAmount->GetValue();
		mpEmitter->SetMinBounceAmount(vTemp.x);
		mpEmitter->SetMaxBounceAmount(vTemp.y);
	}

	///////////////////////////////////////////////////////////////////////
	// Tab Rotation
	else if(apInput==mpInpUsePartSpin)
		mpEmitter->SetUsePartSpin(mpInpUsePartSpin->GetValue());

	else if(apInput==mpInpSpinType)
		mpEmitter->SetPartSpinType((ePEPartSpinType)mpInpSpinType->GetValue());

	else if(apInput==mpInpSpinVelRange)
	{
		cVector2f vTemp = mpInpSpinVelRange->GetValue();
		mpEmitter->SetMinSpinRange(vTemp.x);
		mpEmitter->SetMaxSpinRange(vTemp.y);
	}
	else if(apInput==mpInpUseRev)
		mpEmitter->SetUseRevolution(mpInpUseRev->GetValue());

	else if(apInput==mpInpMinRevVel)
		mpEmitter->SetMinRevVel(mpInpMinRevVel->GetValue());

	else if(apInput==mpInpMaxRevVel)
		mpEmitter->SetMaxRevVel(mpInpMaxRevVel->GetValue());
	

	///////////////////////////////////////////////////////////////////////
	// Tab Start
	else if(apInput==mpInpStartType)
		mpEmitter->SetStartPosType((ePEStartPosType)mpInpStartType->GetValue());

	else if(apInput==this->mpInpBoxStartMinPos)
		mpEmitter->SetMinStartPos(mpInpBoxStartMinPos->GetValue());

	else if(apInput==mpInpBoxStartMaxPos)
		mpEmitter->SetMaxStartPos(mpInpBoxStartMaxPos->GetValue());

	else if(apInput==mpInpSphStartMinAng)
		mpEmitter->SetMinStartAngles(mpInpSphStartMinAng->GetValue());

	else if(apInput==mpInpSphStartMaxAng)
		mpEmitter->SetMaxStartAngles(mpInpSphStartMaxAng->GetValue());

	else if(apInput==this->mpInpSphStartRadius)
	{
		cVector2f vTemp = mpInpSphStartRadius->GetValue();
		mpEmitter->SetMinStartRadius(vTemp.x);
		mpEmitter->SetMaxStartRadius(vTemp.y);
	}

	///////////////////////////////////////////////////////////////////////
	// Tab Color
	else if(apInput==this->mpInpMinCol)
		mpEmitter->SetMinStartColor(mpInpMinCol->GetValue());

	else if(apInput==this->mpInpMaxCol)
		mpEmitter->SetMaxStartColor(mpInpMaxCol->GetValue());

	else if(apInput==this->mpInpStartRelCol)
		mpEmitter->SetStartRelColor(mpInpStartRelCol->GetValue());

	else if(apInput==mpInpMiddleRelCol)
		mpEmitter->SetMiddleRelColor(mpInpMiddleRelCol->GetValue());

	else if(apInput==mpInpEndRelCol)
		mpEmitter->SetEndRelColor(mpInpEndRelCol->GetValue());

	else if(apInput==mpInpMiddleRelColStart)
		mpEmitter->SetMiddleRelColorTime(mpInpMiddleRelColStart->GetValue());

	else if(apInput==mpInpMiddleRelColLength)
		mpEmitter->SetMiddleRelColorLength(mpInpMiddleRelColLength->GetValue());

	///////////////////////////////////////////////////////////////////////
	// Tab Movement
	else if(apInput==mpInpVelType)
		mpEmitter->SetStartVelType((ePEStartPosType)mpInpVelType->GetValue());

	else if(apInput==mpInpCoordSys)
		mpEmitter->SetCoordSystem((eParticleEmitterCoordSystem)mpInpCoordSys->GetValue());

	else if(apInput==mpInpUseDir)
		mpEmitter->SetUsesDirection(mpInpUseDir->GetValue());

	else if(apInput==mpInpGravType)
		mpEmitter->SetGravityType((ePEGravityType)mpInpGravType->GetValue());

	else if(apInput==mpInpGravAcc)
		mpEmitter->SetGravityAcc(mpInpGravAcc->GetValue());

	else if(apInput==mpInpMinVel)
		mpEmitter->SetMinStartVel(mpInpMinVel->GetValue());

	else if(apInput==mpInpMaxVel)
		mpEmitter->SetMaxStartVel(mpInpMaxVel->GetValue());

	else if(apInput==mpInpSphVelMinAng)
		mpEmitter->SetMinStartVelAngles(mpInpSphVelMinAng->GetValue());

	else if(apInput==mpInpSphVelMaxAng)
		mpEmitter->SetMaxStartVelAngles(mpInpSphVelMaxAng->GetValue());

	else if(apInput==mpInpSphVelSpeed)
	{
		cVector2f vTemp = mpInpSphVelSpeed->GetValue();
		mpEmitter->SetMinStartVelSpeed(vTemp.x);
		mpEmitter->SetMaxStartVelSpeed(vTemp.y);
	}

	else if(apInput==mpInpMinAcc)
		mpEmitter->SetMinStartAcc(mpInpMinAcc->GetValue());

	else if(apInput==mpInpMaxAcc)
		mpEmitter->SetMaxStartAcc(mpInpMaxAcc->GetValue());

	else if(apInput==mpInpSpeedMul)
	{
		cVector2f vTemp = mpInpSpeedMul->GetValue();
		mpEmitter->SetMinSpeedMultiply(vTemp.x);
		mpEmitter->SetMaxSpeedMultiply(vTemp.y);
	}

	else if(apInput==mpInpMaxSpeed)
	{
		cVector2f vTemp = mpInpMaxSpeed->GetValue();
		mpEmitter->SetMinVelMaximum(vTemp.x);
		mpEmitter->SetMaxVelMaximum(vTemp.y);
	}

    ///////////////////////////////////////////////////////////////////////
	// Tab Life
	else if(apInput==mpInpLifeSpan)
	{
		cVector2f vTemp = mpInpLifeSpan->GetValue();
		mpEmitter->SetMinLifeSpan(vTemp.x);
		mpEmitter->SetMaxLifeSpan(vTemp.y);
	}

	else if(apInput==mpInpDeathType)
		mpEmitter->SetDeathType((ePEDeathType)mpInpDeathType->GetValue());

	else if(apInput==mpInpDeathPS)
		mpEmitter->SetDeathPS(cString::To8Char(mpInpDeathPS->GetValue()));

	///////////////////////////////////////////////////////////////////////
	// Tab Material
	else if(apInput==mpInpMaterial)
		mpEmitter->SetMaterial(cString::To8Char(mpInpMaterial->GetValue()));

	else if(apInput==mpInpNumFiles)
		mpEmitter->SetNumFiles((int)mpInpNumFiles->GetValue());

	else if(apInput==mpInpAnimLen)
		mpEmitter->SetAnimLength(mpInpAnimLen->GetValue());

	else if(apInput==mpInpSubDAmount)
		mpEmitter->SetSubDivAmount(mpInpSubDAmount->GetValue());

	else if(apInput==mpInpSubDType)
		mpEmitter->SetSubDivisionType((ePESubDivType)mpInpSubDType->GetValue());



	mpEditor->SetLayoutNeedsUpdate(true);
	///////////////////////////////////////////////////////
	// Update particle system after setting values
	mpEditor->GetEditorWorld()->IncModifications();
	((cParticleEditorWorld*)mpEditor->GetEditorWorld())->UpdateParticleSystem();

	return true;
}

//-------------------------------------------------------------
