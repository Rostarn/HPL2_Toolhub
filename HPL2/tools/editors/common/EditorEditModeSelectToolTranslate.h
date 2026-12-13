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

#ifndef HPLEDITOR_EDITOR_EDIT_MODE_SELECT_TOOL_TRANSLATE_H
#define HPLEDITOR_EDITOR_EDIT_MODE_SELECT_TOOL_TRANSLATE_H


#include "EditorEditModeSelectTool.h"
//---------------------------------------------------------------------------

////////////////////////////////////////////////////////////////////////////
// SELECT TOOL TRANSLATE
////////////////////////////////////////////////////////////////////////////

//---------------------------------------------------------------------------

class cEditorEditModeSelectToolTranslate : public cEditorEditModeSelectTool
{
public:
	cEditorEditModeSelectToolTranslate(cEditorEditModeSelect* apParent, cEditorSelection* apSelection);

	bool IsActive();

	void OnEditorUpdate();
	bool CanStartWithModifiers();
	bool OnViewportMouseDown(int alButtons);
	bool OnViewportMouseUp(int alButtons);
	void Reset();

	bool CheckRayIntersectsAxis(eSelectToolAxis aeAxis, const cVector3f& avRayStart, const cVector3f& avRayEnd);

	void CheckMouseOverAxis();

	void UpdateTransformation();

	void StartTransform(const cVector3f& avEditCursor);

	cMatrixf& GetTransformMatrix();

	iEditorAction* CreateAction();


	void DrawAxes(cEditorWindowViewport* apViewport, cRendererCallbackFunctions *apFunctions, float afAxisLength);

	void UpdateToolBoundingVolume();

protected:
	void CollectDragStartSnapPoints();
	cVector3f FindClosestDragStartSnapPoint(const cVector3f& avTargetWorldPos);

public:
	cVector3f mvAxisMin[3];
	cVector3f mvAxisMax[3];
	cVector3f mvHeadMin[3];
	cVector3f mvHeadMax[3];

	cVector3f mvAxesPlaneBoxMin;
	cVector3f mvAxesPlaneBoxMax[3];

	tVertexVec mvArrowQuads[4];

	cPlanef mTranslationPlane;

	// Shift vertex snapping state
	cVector3f mvDragStartCenter;
	tVector3fVec mvDragStartSnapPoints;
	bool mbDragShift;
	bool mbSnapVertexFound;
	bool mbUsedVertexSnap;
	bool mbPendingVertexSnapAction;
	cVector3f mvSnapVertexPos;
	cVector3f mvSnapSourcePos;
};
#endif // HPLEDITOR_EDITOR_EDIT_MODE_SELECT_TOOL_TRANSLATE_H
