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
#include "ParticleEditorWorld.h"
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
	float fTopY = mpEditor->GetTopOffset() + 128.0f;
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

	float fTopY = mpEditor->GetTopOffset() + 128;
	float fAvailH = mpSet->GetVirtualSize().y - fTopY - 4;
	if(fAvailH < 240.0f) fAvailH = 240.0f;
	SetSize(cVector2f(512, fAvailH));
	SetPosition(cVector3f(0, fTopY, 0.1f));

	mpWhiteGfx = mpSet->GetGui()->CreateGfxFilledRect(cColor(1, 1), eGuiMaterial_Alpha);
	if(mpEditor && mpEditor->GetEngine())
		mpCircleGfx = cToolhubTheme::LoadHiDpiIcon(mpEditor->GetEngine(), "ui_shape_circle", cVector2f(10.0f, 10.0f));

	mpTFCategories = mpSet->CreateWidgetTabFrame(cVector3f(5,5,0.1f), GetSize()-cVector2f(10,10), _W(""), mpBGFrame, false, true);

	cWidgetTab* pTab = NULL;
	cWidgetGroup* pGroup = NULL;
	iEditorInput* pInp = NULL;
	cVector3f vPos;

	//////////////////////////////////////////////////////
	// Tab General
	pTab = mpTFCategories->AddTab(_W("General"));
	{
		pGroup = mpSet->CreateWidgetGroup(cVector3f(10,35,0.1f), cVector2f(204,320), _W("General"), pTab);
		vPos = cVector3f(10,12,0.1f);
		mpInpName = CreateInputString(vPos, _W("Name"), "InputName", pGroup);
		pInp = mpInpName;
		vPos.y += pInp->GetSize().y + 2;
		mpInpMaxParticles = CreateInputNumber(vPos, _W("Max particles"), "InputMaxParticles", pGroup);
		pInp = mpInpMaxParticles;
		vPos.y += pInp->GetSize().y + 2;
		mpInpParticlesPerSec = CreateInputNumber(vPos, _W("Particles per sec"), "InputParticlesPerSec", pGroup);
		pInp = mpInpParticlesPerSec;
		vPos.y += pInp->GetSize().y + 2;
		mpInpStartTimeOffset = CreateInputNumber(vPos, _W("Start time offset(s)"), "InputStartTimeOffset", pGroup);
		pInp = mpInpStartTimeOffset;
		vPos.y += pInp->GetSize().y + 4;
		mpInpRespawn = CreateInputBool(vPos, _W("Respawn dead particles"), "InputRespawnDeadParticles", pGroup);
		vPos.y += mpInpRespawn->GetSize().y + 4;
		mpInpWarmUpTime = CreateInputNumber(vPos, _W("Warmup time(s)"), "InputWarmupTime", pGroup);
		vPos.y += mpInpWarmUpTime->GetSize().y + 2;
		mpInpWarmUpStepsPerSec = CreateInputNumber(vPos, _W("Warmup Steps/Sec"), "InputWarmupSteps", pGroup);
		mpInpWarmUpStepsPerSec->SetLowerBound(true, 1.0f);

		pGroup = mpSet->CreateWidgetGroup(cVector3f(224, 35, 0.1f), cVector2f(252, 152), _W("Pause"), pTab);
		vPos = cVector3f(10,12,0.1f);
		mpInpLength = CreateInputVec2(vPos, _W("Length(s)"), "InputLength", pGroup, 50, lstLabelMinMax);
		vPos.y += mpInpLength->GetSize().y + 6;
		mpInpInterval = CreateInputVec2(vPos, _W("Interval(s)"), "InputInterval", pGroup, 50, lstLabelMinMax);
		
		pGroup = mpSet->CreateWidgetGroup(cVector3f(224, 200, 0.1f), cVector2f(252, 155), _W("Offset"), pTab);
		vPos = cVector3f(10,12,0.1f);
		mpInpOffsetPos = CreateInputVec3(vPos, _W("Position(m)"), "InputPosition", pGroup, 50, lstLabelXYZ);
		pInp = mpInpOffsetPos;
		vPos.y += pInp->GetSize().y + 6;
		mpInpOffsetAng = CreateInputVec3(vPos, _W("Angles(deg)"), "InputAngles", pGroup, 50, lstLabelXYZ);
	}
	//////////////////////////////////////////////////////
	// Tab Start
	pTab = mpTFCategories->AddTab(_W("Start"));
	{
		pGroup = mpSet->CreateWidgetGroup(cVector3f(10,35,0.1f), cVector2f(466,100), _W("General"), pTab);
		vPos = cVector3f(10,12,0.1f);

		tWStringList lstValues;
		lstValues.push_back(_W("Box"));
		lstValues.push_back(_W("Sphere"));
		mpInpStartType = CreateInputEnum(vPos, _W("Start Type"), "InputStartType", lstValues, pGroup);

		pGroup = mpSet->CreateWidgetGroup(cVector3f(10,150,0.1f), cVector2f(466,100), _W("Box Start"), pTab);
		vPos = cVector3f(10,12,0.1f);

		mpInpBoxStartMinPos = CreateInputVec3(vPos, _W("Min Position(m)"), "InputMinPosition", pGroup, 50, lstLabelXYZ);
		vPos.x += mpInpBoxStartMinPos->GetSize().x + 14;
		mpInpBoxStartMaxPos = CreateInputVec3(vPos, _W("Max Position(m)"), "InputMaxPosition", pGroup, 50, lstLabelXYZ);

		pGroup = mpSet->CreateWidgetGroup(cVector3f(10,264,0.1f), cVector2f(466,86), _W("Sphere Start"), pTab);
		vPos = cVector3f(10,18,0.1f);
		mpInpSphStartMinAng = CreateInputVec2(vPos, _W("Min Angles(deg)"), "InputMinAngles", pGroup, 50, lstLabelXYZ);
		vPos.x += mpInpSphStartMinAng->GetSize().x + 18;
		mpInpSphStartMaxAng = CreateInputVec2(vPos, _W("Max Angles(deg)"), "InputMaxAngles", pGroup, 50, lstLabelXYZ);
		vPos.x += mpInpSphStartMaxAng->GetSize().x + 18;
		mpInpSphStartRadius = CreateInputVec2(vPos, _W("Radius(m)"), "InputRadius", pGroup, 50, lstLabelMinMax);
	}
    
	//////////////////////////////////////////////////////
	// Tab Movement
	pTab = mpTFCategories->AddTab(_W("Movement"));
	{
		tWStringList lstValues;
		lstValues.push_back(_W("Box"));
		lstValues.push_back(_W("Sphere"));

		pGroup = mpSet->CreateWidgetGroup(cVector3f(10,35,0.1f), cVector2f(228,112), _W("General"), pTab);
		vPos = cVector3f(10,12,0.1f);
		mpInpVelType = CreateInputEnum(vPos, _W("Velocity Type"), "", lstValues, pGroup);
		lstValues.clear();
		lstValues.push_back(_W("World"));
		lstValues.push_back(_W("Local"));
		mpInpCoordSys = CreateInputEnum(vPos + cVector3f(mpInpVelType->GetSize().x + 8, 0, 0), _W("Coord System"), "", lstValues, pGroup);
		vPos.y += mpInpVelType->GetSize().y + 8;
		mpInpUseDir = CreateInputBool(vPos, _W("Uses Direction"), "InputUseDir", pGroup);

		pGroup = mpSet->CreateWidgetGroup(cVector3f(248,35,0.1f), cVector2f(228,112), _W("Gravity"), pTab);
		vPos = cVector3f(10,12,0.1f);

		lstValues.clear();
		lstValues.push_back(_W("None"));
		lstValues.push_back(_W("Vector"));
		lstValues.push_back(_W("Center"));
		mpInpGravType = CreateInputEnum(vPos, _W("Gravity Type"), "", lstValues, pGroup);
		vPos.y += mpInpGravType->GetSize().y + 4;
		mpInpGravAcc = CreateInputVec3(vPos, _W("Acceleration(m/s^2)"), "InputAccel", pGroup,50,lstLabelXYZ);

		pGroup = mpSet->CreateWidgetGroup(cVector3f(10, 160, 0.1f), cVector2f(466, 102), _W("Box velocity"), pTab);

		vPos = cVector3f(10,12,0.1f);
		mpInpMinVel = CreateInputVec3(vPos, _W("Min velocity(m/s)"), "InputMinVel", pGroup, 50,lstLabelXYZ);
		vPos.x += mpInpMinVel->GetSize().x + 20;
		mpInpMaxVel = CreateInputVec3(vPos, _W("Max velocity(m/s)"), "InputMaxVel", pGroup, 50,lstLabelXYZ);

		pGroup = mpSet->CreateWidgetGroup(cVector3f(10, 274, 0.1f), cVector2f(466, 86), _W("Sphere Velocity"), pTab);
		vPos = cVector3f(10,18,0.1f);
		mpInpSphVelMinAng = CreateInputVec2(vPos, _W("Min Angles(deg)"), "InputSphVelMinAngles", pGroup, 50,lstLabelXYZ);
		vPos.x += mpInpSphVelMinAng->GetSize().x + 18;
		mpInpSphVelMaxAng = CreateInputVec2(vPos, _W("Max Angles(deg)"), "InputSphVelMaxAngles", pGroup, 50,lstLabelXYZ);
		vPos.x += mpInpSphVelMaxAng->GetSize().x + 18;
		mpInpSphVelSpeed = CreateInputVec2(vPos, _W("Speed(m/s)"), "InputSphVelSpeed", pGroup, 50,lstLabelMinMax);
		
		pGroup = mpSet->CreateWidgetGroup(cVector3f(10, 372, 0.1f), cVector2f(466, 152), _W("Acceleration"), pTab);
		vPos = cVector3f(10,12,0.1f);
		mpInpMinAcc = CreateInputVec3(vPos, _W("Min acceleration(m/s^2)"), "InputMinAccel", pGroup, 50,lstLabelXYZ);
		mpInpSpeedMul = CreateInputVec2(vPos + cVector3f(0,mpInpMinAcc->GetSize().y + 6,0), _W("Speed multiplier"), "InputSpeedMul", pGroup, 50,lstLabelMinMax);
		vPos = cVector3f(240,12,0.1f);
		mpInpMaxAcc = CreateInputVec3(vPos, _W("Max acceleration(m/s^2)"), "InputMaxAccel", pGroup, 50,lstLabelXYZ);
		mpInpMaxSpeed = CreateInputVec2(vPos + cVector3f(0,mpInpMaxAcc->GetSize().y + 6,0), _W("Maximum speed"), "InputMaxSpeed", pGroup, 50,lstLabelMinMax);
	}

	//////////////////////////////////////////////////////
	// Tab Rendering
	pTab = mpTFCategories->AddTab(_W("Rendering"));
	{
		tWStringList lstValues;
		pGroup = mpSet->CreateWidgetGroup(cVector3f(10,35,0.1f), cVector2f(466, 86), _W("General"), pTab);
		vPos = cVector3f(10,12,0.1f);
		lstValues.push_back(_W("Point"));
		lstValues.push_back(_W("Line"));
		lstValues.push_back(_W("Axis"));
		mpInpDrawType = CreateInputEnum(vPos, _W("Draw Type"), "InputDrawType", lstValues, pGroup);
		pInp = mpInpDrawType;
		vPos.x += pInp->GetSize().x + 28;
		mpInpMulRGBWithAlpha = CreateInputBool(vPos + cVector3f(0, 14, 0), _W("Multiply RGB with alpha"), "InputMulRGB", pGroup);

		pGroup = mpSet->CreateWidgetGroup(cVector3f(10, 134, 0.1f), cVector2f(466, 94), _W("Size"), pTab);
		vPos = cVector3f(10,12,0.1f);
		mpInpMinSize = CreateInputVec2(vPos, _W("Min Size(m)"), "InputMinSize", pGroup, 50,lstLabelXYZ);
		pInp = mpInpMinSize;
		mpInpMaxSize = CreateInputVec2(vPos + cVector3f(pInp->GetSize().x + 28,0,0), _W("Max Size(m)"), "InputMaxSize", pGroup, 50,lstLabelXYZ);
		pInp = mpInpMaxSize;
		vPos.y += pInp->GetSize().y;

		pGroup = mpSet->CreateWidgetGroup(cVector3f(10, 242, 0.1f), cVector2f(466, 162), _W("Size Fading"), pTab);
		vPos = cVector3f(10,12,0.1f);
		mpInpStartRelSize = CreateInputNumber(vPos, _W("Start Relative Size:"), "InputStartRelSize", pGroup);
		mpInpMiddleRelSizeStart = CreateInputNumber(cVector3f(236, vPos.y, 0.1f), _W("Middle Relative start:"), "InputMidRelSizeStart", pGroup);
		vPos.y += mpInpStartRelSize->GetSize().y + 6;
		mpInpMiddleRelSize = CreateInputNumber(vPos, _W("Middle Relative Size:"), "InputMidRelSize", pGroup);
		mpInpMiddleRelSizeLength = CreateInputNumber(cVector3f(236, vPos.y, 0.1f), _W("Middle Relative length:"), "InputMidRelLen", pGroup);
		vPos.y += mpInpMiddleRelSize->GetSize().y + 6;
		mpInpEndRelSize = CreateInputNumber(vPos, _W("End Relative Size:"), "InputEndRelSize", pGroup);

		// Live Size-over-Lifetime curve preview
		pGroup = mpSet->CreateWidgetGroup(cVector3f(10, 414, 0.1f), cVector2f(466, 114), _W("Size Over Lifetime Preview (0% -> 100%)"), pTab);
		mpSizeCurveFrame = mpSet->CreateWidgetFrame(cVector3f(8, 16, 0.2f), cVector2f(450, 90), true, pGroup);
		mpSizeCurveFrame->SetDrawBackground(true);
		mpSizeCurveFrame->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(SizeCurve_OnDraw));
	}


	//////////////////////////////////////////////////////
	// Tab Color
	pTab = mpTFCategories->AddTab(_W("Color"));
	{
		pGroup = mpSet->CreateWidgetGroup(cVector3f(10,35,0.1f), cVector2f(466, 96), _W("General"), pTab);
		vPos = cVector3f(10,14,0.1f);
		mpInpMinCol = CreateInputColorFrame(vPos, _W("Min Color"), "InputMinCol", pGroup);
		vPos.x += mpInpMinCol->GetSize().x + 24;
		mpInpMaxCol = CreateInputColorFrame(vPos, _W("Max Color"), "InputMaxCol", pGroup);

		pGroup = mpSet->CreateWidgetGroup(cVector3f(10, 144, 0.1f), cVector2f(466, 142), _W("Fading"), pTab);
		vPos = cVector3f(10,14,0.1f);
		mpInpStartRelCol = CreateInputColorFrame(vPos, _W("Start Relative Color"), "InputStartRelCol", pGroup);
		mpInpMiddleRelColStart = CreateInputNumber(cVector3f(215, vPos.y, 0.1f), _W("Middle relative start"), "InputMidRelStart", pGroup);
		mpInpMiddleRelColStart->SetLayoutStyle(eEditorInputLayoutStyle_RowLabelOnLeft);
		mpInpMiddleRelColStart->UpdateLayout();
        vPos.y += mpInpMiddleRelColStart->GetSize().y + 12;
		mpInpMiddleRelCol = CreateInputColorFrame(vPos, _W("Middle Relative Color"), "InputMidRelCol", pGroup);
		mpInpMiddleRelColLength = CreateInputNumber(cVector3f(215, vPos.y, 0.1f), _W("Middle relative length"), "InputMidRelLen", pGroup);
		mpInpMiddleRelColLength->SetLayoutStyle(eEditorInputLayoutStyle_RowLabelOnLeft);
		mpInpMiddleRelColLength->UpdateLayout();
		vPos.y += mpInpMiddleRelColLength->GetSize().y + 12;
		mpInpEndRelCol = CreateInputColorFrame(vPos, _W("End Relative Color"), "InputEndRelCol", pGroup);

		// Live Color & Alpha Gradient over lifetime preview
		pGroup = mpSet->CreateWidgetGroup(cVector3f(10, 298, 0.1f), cVector2f(466, 108), _W("Color & Alpha Over Lifetime (0% -> 100%)"), pTab);
		mpColorGradFrame = mpSet->CreateWidgetFrame(cVector3f(8, 16, 0.2f), cVector2f(450, 84), true, pGroup);
		mpColorGradFrame->SetDrawBackground(true);
		mpColorGradFrame->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(ColorGrad_OnDraw));
	}

	//////////////////////////////////////////////////////
	// Tab Life
	pTab = mpTFCategories->AddTab(_W("Life"));
	{
		pGroup = mpSet->CreateWidgetGroup(cVector3f(10,35,0.1f), cVector2f(200,100), _W("Life"), pTab);
		vPos = cVector3f(10,12,0.1f);
		mpInpLifeSpan = CreateInputVec2(vPos, _W("Life Span(s)"), "InputLifeSpan", pGroup, 50,lstLabelMinMax, eEditorInputLayoutStyle_ColumnLabelOnTop);

		pGroup = mpSet->CreateWidgetGroup(cVector3f(220,35,0.1f), cVector2f(250,100), _W("Death"), pTab);
		vPos = cVector3f(10,12,0.1f);
		tWStringList lstValues;
		lstValues.push_back(_W("Age"));
		mpInpDeathType = CreateInputEnum(vPos, _W("Death Type"), "", lstValues, pGroup);
		vPos.x += mpInpDeathType->GetSize().x + 12;
		mpInpDeathPS = CreateInputFile(vPos, _W("PS created at death"), "InputDeathPS", pGroup);
		mpInpDeathPS->SetBrowserType(eEditorResourceType_ParticleSystem);
	}

	//////////////////////////////////////////////////////
	// Tab Material
	pTab = mpTFCategories->AddTab(_W("Material"));
	{
		pGroup = mpSet->CreateWidgetGroup(cVector3f(10,35,0.1f), cVector2f(296, 116), _W("Material"), pTab);
		vPos = cVector3f(10,12,0.1f);
		mpInpMaterial = CreateInputFile(vPos, _W("Material file"), "InputMatFile", pGroup);
		mpInpMaterial->SetBrowserType(eEditorResourceType_Material);
		mpInpMaterial->SetInitialPath(cString::AddSlashAtEndW(mpEditor->GetMainLookUpDir(eDir_Particles)) + _W("materials"));
		vPos.y += mpInpMaterial->GetSize().y + 6;
		mpInpNumFiles = CreateInputNumber(vPos, _W("Number of files"), "InputNumFiles", pGroup);
		vPos.x += mpInpNumFiles->GetSize().x + 14;
		mpInpAnimLen = CreateInputNumber(vPos, _W("Animation length(s)"), "InputAnimLen", pGroup);

		pGroup = mpSet->CreateWidgetGroup(cVector3f(316,35,0.1f), cVector2f(160, 116), _W("Sub Division"), pTab);
		vPos = cVector3f(10,12,0.1f);
		mpInpSubDAmount = CreateInputVec2(vPos, _W("Amount"), "InpSDAmount", pGroup, 50,lstLabelXYZ);
		vPos.y += mpInpSubDAmount->GetSize().y + 6;
		tWStringList lstValues;
		lstValues.push_back(_W("Random"));
		lstValues.push_back(_W("Animation"));
		mpInpSubDType = CreateInputEnum(vPos, _W("Type"), "", lstValues, pGroup);
	}

	//////////////////////////////////////////////////////
	// Tab Rotation
	pTab = mpTFCategories->AddTab(_W("Rotation"));
	{
		tWStringList lstValues;
		pGroup = mpSet->CreateWidgetGroup(cVector3f(10,35,0.1f), cVector2f(466, 184), _W("General"), pTab);
		vPos = cVector3f(10,12,0.1f);
		mpInpUsePartSpin = CreateInputBool(vPos, _W("Use Particle Spinning"), "InputUsePartSpin", pGroup);
		pInp = mpInpUsePartSpin;
		vPos.y+=pInp->GetSize().y + 8;
		lstValues.push_back(_W("Constant"));
		lstValues.push_back(_W("Movement"));
		mpInpSpinType = CreateInputEnum(vPos, _W("Spin Type"), "InputSpinType", lstValues, pGroup);
		vPos.y += mpInpSpinType->GetSize().y + 8;
		mpInpSpinVelRange = CreateInputVec2(vPos,_W("Spin Velocity Range(rad/s)"), "InputSpinVelRange", pGroup, 50,lstLabelMinMax);
		vPos = cVector3f(236,12,0.1f);
		mpInpUseRev = CreateInputBool(vPos, _W("Use Revolution"), "InputUseRev", pGroup);
		pInp = mpInpUseRev;
		vPos.y += pInp->GetSize().y + 8;
		mpInpMinRevVel = CreateInputVec3(vPos,_W("Min"), "InputMinRevVel", pGroup, 50,lstLabelXYZ);
		pInp = mpInpMinRevVel;
		vPos.y += pInp->GetSize().y + 6;
		mpInpMaxRevVel = CreateInputVec3(vPos,_W("Max"), "InputMaxRevVel", pGroup, 50,lstLabelXYZ);
	}
	
	//////////////////////////////////////////////////////
	// Tab Collision
	pTab = mpTFCategories->AddTab(_W("Collision"));
	{
		pGroup = mpSet->CreateWidgetGroup(cVector3f(10,35,0.1f), cVector2f(466, 124), _W("General"), pTab);
		vPos = cVector3f(10,12,0.1f);
		mpInpUseCollision = CreateInputBool(vPos + cVector3f(0, 12, 0), _W("Use Collisions"), "InputUseCollisions", pGroup);
		mpInpUpdateRate = CreateInputNumber( vPos + cVector3f(170, 0, 0), _W("Update Rate"), "InputUpdRate", pGroup);
		vPos.y += 52;
        mpInpMaxCollisions = CreateInputVec2(vPos, _W("Max Collisions"), "InputCol", pGroup, 50,lstLabelMinMax);
		pInp = mpInpMaxCollisions;
		vPos.x += pInp->GetSize().x + 24;
		mpInpBounceAmount = CreateInputVec2(vPos, _W("Bounce Amount"), "InputBounce", pGroup, 50, lstLabelMinMax);	
	}
}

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
