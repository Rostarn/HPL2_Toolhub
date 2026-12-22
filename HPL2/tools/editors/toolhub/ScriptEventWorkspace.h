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

#ifndef HPL2_TOOLHUB_SCRIPT_EVENT_WORKSPACE_H
#define HPL2_TOOLHUB_SCRIPT_EVENT_WORKSPACE_H

#include "../common/EditorWindow.h"
#include "ScriptEventTimeline.h"
#include "ScriptEditorWindow.h"

#include <map>
#include <set>
#include <vector>

//--------------------------------------------------------------------

class cScriptEventWorkspace
{
public:
	cScriptEventWorkspace(cScriptEditorWindow* apOwner, iEditorBase* apEditor, cGuiSet* apSet, cWidgetFrame* apParent);
	~cScriptEventWorkspace();

	void Init(cGuiGfxElement* apWhiteGfx, iFontData* apUiFont, iFontData* apCodeFont);
	void SetBounds(const cVector3f& avPos, const cVector2f& avSize);
	void SetVisible(bool abVisible);
	bool IsVisible() const { return mbVisible; }
	void ApplyTheme();
	void SetCodeFont(iFontData* apCodeFont);

	cScriptEventProject& GetProject() { return mProject; }
	const cScriptEventProject& GetProject() const { return mProject; }

	void SetMapObjects(const std::vector<cScriptMapObjectEntry>& avObjects);
	void RefreshAfterProjectLoad();
	void FocusTimeline();
	void StopPlayback();
	void DeactivateLive3DPreview();
	void Update(float afTimeStep);

	void SetOnProjectModifiedCallback(void* apObj, tGuiCallbackFunc apCallback);

protected:
	struct sClipDrawRect
	{
		int mlClipId;
		float mfX, mfY, mfW, mfH;
		bool mbCanResize;
	};

	struct sAudioWaveformData
	{
		std::vector<float> mvPeaks;
		float mfNaturalDuration;
		bool mbValid;

		sAudioWaveformData() : mfNaturalDuration(0.0f), mbValid(false) {}
	};

	struct sActiveAudioHandle
	{
		cSoundEntry* mpEntry;
		int mlId;
		int mlClipId;
		float mfStartTime;
		float mfDuration;
		bool mbApplyEnvelope;
	};

	// Layout & visual helpers
	void UpdateInnerLayout();
	void RebuildSequenceCombo();
	void RebuildPaletteList();
	void SyncSequenceSettingsUI();
	void SyncClipInspectorUI();
	void PopulateMapTargetCombo(cWidgetComboBox* apCombo, const tString& asCurrentVal, const tString& asPreferCategory);
	bool LookupMapObjectPosition(const tString& asName, cVector3f& avOutPos) const;
	void SyncAllCameraPositionsFromMap();
	void UpdateTimecodeLabel();
	void UpdateClipHpsPreview();

	// Timeline geometry & hit testing
	float TimeToCanvasX(float afTime) const;
	float CanvasXToTime(float afX) const;
	float SnapTime(float afTime) const;
	float ApplyMagneticSnap(float afTime, float afClipDur, const std::set<int>& asetIgnoreIds);
	float LaneToCanvasY(int alLane) const;
	int CanvasYToLane(float afLocalY) const;
	void UpdateTimelineScrollbars();
	void FitSequenceToView();
	void SplitSelectedClipAtPlayhead();
	void NudgeSelectedClips(float afDeltaSec, int alDeltaLane);
	bool IsClipSelected(int alClipId) const;
	void ComputeClipRects(std::vector<sClipDrawRect>& avOut) const;
	void GetAudioWaveArea(const sClipDrawRect& aRect, float& afOutTop, float& afOutH) const;
	cVector2f EnvPointToCanvas(const sClipDrawRect& aRect, const cAudioEnvPoint& aPt) const;
	bool HitTestEnvelopePoint(const cVector2f& avLocal, int& alOutClipId, int& alOutPtIdx) const;
	int HitTestClip(const cVector2f& avLocal, bool& abOutResizeEdge) const;
	bool SyncClipDurationToAudio(cScriptEventClip& aClip, const tWString& asPickedFullPath = _W(""));

	// Drawing
	void DrawPreviewMonitor();
	void DrawTimelineCanvas();
	void DrawPaletteDragOverlay();
	void DrawRectBorder(const cVector3f& avPos, const cVector2f& avSz, const cColor& aCol);
	void DrawLineSegment(const cVector2f& avA, const cVector2f& avB, float afZ, float afThickness, const cColor& aCol);

	// Real Audio Waveform Decoder & Cache (.ogg / .wav / .snt)
	const sAudioWaveformData* GetOrLoadWaveform(const tString& asAudioFile);
	bool DecodeOggWaveform(const tWString& asFullPath, sAudioWaveformData& aOut);
	bool DecodeWavWaveform(const tWString& asFullPath, sAudioWaveformData& aOut);

	// Playback & audio
	void StartPlayback();
	void PausePlayback();
	void RewindPlayback();
	void TriggerAudioForClip(const cScriptEventClip& aClip, bool abApplyEnvelope, float afSeekOffsetSec = 0.0f);
	void StopAllPreviewAudio();
	float ProbeAudioDurationSeconds(const tWString& asFilePath);

	// Live 3D In-Game Scene Preview (renders open Level Editor cWorld* inside Event Creator!)
	bool EnsureLive3DPreviewResources();
	void DestroyLive3DPreviewResources();
	void RestoreLive3DWorldState();
	void UpdateLive3DPreview(float afTimeStep);

	// Undo / Redo & notifications
	void PushUndo();
	void Undo();
	void Redo();
	void NotifyProjectModified();
	void CommitInspectorChanges(bool abPushUndo);

	cScriptEventSequence* GetActiveSequence();
	const cScriptEventSequence* GetActiveSequence() const;
	cScriptEventClip* GetSelectedClip();
	const cScriptEventClip* GetSelectedClip() const;

	// Callbacks - Top bar
	bool SeqCombo_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(SeqCombo_Changed);

	bool BtnNewSeq_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnNewSeq_Pressed);

	bool BtnAddTemplate_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnAddTemplate_Pressed);

	bool BtnDelSeq_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnDelSeq_Pressed);

	bool BtnPlayPause_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnPlayPause_Pressed);

	bool BtnStop_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnStop_Pressed);

	bool BtnLoop_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnLoop_Pressed);

	bool BtnSplit_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnSplit_Pressed);

	bool BtnSnap_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnSnap_Pressed);

	bool BtnZoomOut_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnZoomOut_Pressed);

	bool BtnZoomIn_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnZoomIn_Pressed);

	bool BtnFit_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnFit_Pressed);

	bool BtnLive3D_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnLive3D_Pressed);

	bool BtnLantern_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnLantern_Pressed);

	bool BtnSyncLang_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnSyncLang_Pressed);

	bool BtnCopyCall_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnCopyCall_Pressed);

	// Callbacks - Left palette & sequence settings
	bool PaletteFilter_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PaletteFilter_Pressed);

	bool PaletteList_DoubleClick(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PaletteList_DoubleClick);

	bool PaletteList_MouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PaletteList_MouseDown);

	bool PaletteList_MouseMove(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PaletteList_MouseMove);

	bool PaletteList_MouseUp(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PaletteList_MouseUp);

	bool Root_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Root_OnDraw);

	bool BtnAddClip_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnAddClip_Pressed);

	bool SeqSettings_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(SeqSettings_Changed);

	// Callbacks - Preview & Timeline Canvas
	bool Preview_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Preview_OnDraw);

	bool Timeline_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Timeline_OnDraw);

	bool Timeline_MouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Timeline_MouseDown);

	bool Timeline_MouseMove(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Timeline_MouseMove);

	bool Timeline_MouseUp(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Timeline_MouseUp);

	bool Timeline_KeyPress(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Timeline_KeyPress);

	bool TimelineVScroll_Move(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(TimelineVScroll_Move);

	bool TimelineHScroll_Move(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(TimelineHScroll_Move);

	// Callbacks - Right Clip Inspector
	bool Inspector_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Inspector_Changed);

	bool InspectorBrowse_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(InspectorBrowse_Pressed);

	bool InspectorBrowse_Callback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(InspectorBrowse_Callback);

	bool InspectorTestSound_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(InspectorTestSound_Pressed);

	bool InspectorColor_Pick(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(InspectorColor_Pick);

	bool InspectorColor_Callback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(InspectorColor_Callback);

	bool BtnDupClip_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnDupClip_Pressed);

	bool BtnDelClip_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnDelClip_Pressed);

	////////////////////////////////////////////////////////////////
	// Data
	cScriptEditorWindow* mpOwner;
	iEditorBase* mpEditor;
	cGuiSet* mpSet;
	cWidgetFrame* mpParent;

	cGuiGfxElement* mpWhiteGfx;
	iFontData* mpUiFont;
	iFontData* mpCodeFont;

	bool mbVisible;
	bool mbSyncingUI;
	cScriptEventProject mProject;
	int mlActiveSeqIdx;
	int mlSelectedClipId;
	std::set<int> msetSelectedClipIds;
	std::set<int> msetMutedLanes;
	int mlPaletteTrackFilter; // -1 = All, 0..3 = specific track
	std::vector<eEventClipType> mvFilteredPaletteTypes;
	std::vector<cScriptMapObjectEntry> mvMapObjects;

	// Timeline view & playback state
	float mfPlayheadTime;
	bool mbPlaying;
	bool mbLoopPlayback;
	bool mbSnapEnabled;
	int mlSnapPresetIdx; // 0=0.25s, 1=0.50s, 2=1.00s, 3=0.10s, 4=Off
	float mfSnapStep;
	float mfPixelsPerSec;
	float mfScrollTime;
	float mfScrollLaneY;
	float mfMagneticSnapLineTime; // >= 0 when magnetically snapped during drag/resize
	std::set<int> msetTriggeredClipsInPlay;
	std::vector<sActiveAudioHandle> mvActiveAudio;

	// Drag interaction state
	enum eDragMode
	{
		eDragMode_None = 0,
		eDragMode_ScrubRuler,
		eDragMode_MoveClip,
		eDragMode_ResizeClip,
		eDragMode_MoveEnvPoint,
		eDragMode_PanTimeline
	};
	eDragMode mDragMode;
	int mlDragClipId;
	int mlDragEnvPtIdx;
	int mlHoverEnvClipId;
	int mlHoverEnvPtIdx;
	float mfDragStartMouseX;
	float mfDragStartMouseY;
	float mfDragOrigTime;
	float mfDragOrigDuration;
	int mlDragOrigLane;
	std::map<int, std::pair<float, int> > mmapDragOrigClips; // clipId -> (origStart, origLane)
	float mfDragOrigScrollTime;
	float mfDragOrigScrollLaneY;
	bool mbDragChanged;

	// Palette-to-Timeline Drag state
	bool mbPaletteDragPending;
	bool mbPaletteDragging;
	eEventClipType mPaletteDragType;
	cVector2f mvPaletteDragStart;
	cVector2f mvPaletteDragCur;

	// Real Audio Waveform Cache (lowercase file key -> normalized peaks)
	std::map<tString, sAudioWaveformData> mmapWaveformCache;

	// Undo / Redo (serialized project snapshots)
	std::vector<tString> mvUndoStack;
	std::vector<tString> mvRedoStack;

	void* mpModCallbackObj;
	tGuiCallbackFunc mpModCallback;

	cColor mPickerColor;
	tWStringVec mvPickerFiles;

	// Live 3D In-Game Scene Preview state
	struct sSavedLightState
	{
		cColor mColor;
		float mfRadius;
		bool mbVisible;
	};
	struct sSavedEntityState
	{
		bool mbVisible;
		cMatrixf mMatrix;
		bool mbHasMatrix;
	};

	bool mbLive3DEnabled;
	bool mbLive3DLanternOn;
	bool mbSavedLevelFullbright;
	iTexture* mpLive3DTex;
	iDepthStencilBuffer* mpLive3DDepth;
	iFrameBuffer* mpLive3DFB;
	cCamera* mpLive3DCam;
	cViewport* mpLive3DViewport;
	cGuiGfxElement* mpLive3DGfx;
	cWorld* mpLive3DWorld;
	cLightPoint* mpLive3DLanternLight;
	std::map<iLight*, sSavedLightState> mmapSavedPreviewLights;
	std::map<cMeshEntity*, sSavedEntityState> mmapSavedPreviewMeshes;
	float mfLive3DAmbientTime;

	////////////////////////////////////////////////////////////////
	// Widgets
	cWidgetFrame* mpRoot;

	// Top bar
	cWidgetFrame* mpTopBar;
	cWidgetFrame* mpTopBarDiv;
	cWidgetLabel* mpLblSeq;
	cWidgetComboBox* mpCmbSeq;
	cWidgetButton* mpBtnNewSeq;
	cWidgetComboBox* mpCmbTemplate;
	cWidgetButton* mpBtnAddTemplate;
	cWidgetButton* mpBtnDelSeq;
	cWidgetButton* mpBtnPlayPause;
	cWidgetButton* mpBtnStop;
	cWidgetButton* mpBtnLoop;
	cWidgetLabel* mpLblTimecode;
	cWidgetButton* mpBtnSplit;
	cWidgetButton* mpBtnSnap;
	cWidgetButton* mpBtnZoomOut;
	cWidgetButton* mpBtnZoomIn;
	cWidgetButton* mpBtnFit;
	cWidgetButton* mpBtnLive3D;
	cWidgetButton* mpBtnLantern;
	cWidgetButton* mpBtnSyncLang;
	cWidgetButton* mpBtnCopyCall;

	// Left Column (Palette + Sequence Settings)
	cWidgetFrame* mpLeftPanel;
	cWidgetFrame* mpLeftDiv;
	cWidgetLabel* mpLblPaletteTitle;
	cWidgetButton* mpBtnPalFilter[5]; // All, Cam, Sfx, Txt, Wld
	cWidgetListBox* mpLstPalette;
	cWidgetButton* mpBtnAddClip;
	cWidgetFrame* mpSeqSettingsFrame;
	cWidgetLabel* mpLblSeqSetTitle;
	cWidgetLabel* mpLblSeqName;
	cWidgetTextBox* mpTxtSeqName;
	cWidgetLabel* mpLblSeqTrigger;
	cWidgetComboBox* mpCmbSeqTrigger;
	cWidgetLabel* mpLblSeqArea;
	cWidgetComboBox* mpCmbSeqArea;
	cWidgetCheckBox* mpChkSeqOnce;
	cWidgetCheckBox* mpChkSeqReturnPlayer;

	// Center Column (Live Preview + Timeline Canvas)
	cWidgetFrame* mpPreviewCanvas;
	cWidgetFrame* mpPreviewDiv;
	cWidgetFrame* mpTimelineCanvas;
	cWidgetSlider* mpVScrollBar;
	cWidgetSlider* mpHScrollBar;

	// Right Column (Clip Inspector)
	cWidgetFrame* mpRightPanel;
	cWidgetFrame* mpRightDiv;
	cWidgetLabel* mpLblInspTitle;
	cWidgetLabel* mpLblInspEmpty;

	cWidgetLabel* mpLblClipLabel;
	cWidgetTextBox* mpTxtClipLabel;
	cWidgetLabel* mpLblClipStart;
	cWidgetTextBox* mpTxtClipStart;
	cWidgetLabel* mpLblClipDur;
	cWidgetTextBox* mpTxtClipDur;

	cWidgetLabel* mpLblTarget;
	cWidgetComboBox* mpCmbTarget;
	cWidgetLabel* mpLblFromArea;
	cWidgetComboBox* mpCmbFromArea;
	cWidgetLabel* mpLblLookTarget;
	cWidgetComboBox* mpCmbLookTarget;
	cWidgetLabel* mpLblFile;
	cWidgetTextBox* mpTxtFile;
	cWidgetButton* mpBtnBrowseFile;
	cWidgetButton* mpBtnTestSound;

	cWidgetLabel* mpLblTextCat;
	cWidgetTextBox* mpTxtTextCat;
	cWidgetLabel* mpLblTextEntry;
	cWidgetTextBox* mpTxtTextEntry;
	cWidgetLabel* mpLblTextBody;
	cWidgetTextBox* mpTxtTextBody;

	cWidgetLabel* mpLblVal1;
	cWidgetTextBox* mpTxtVal1;
	cWidgetLabel* mpLblVal2;
	cWidgetTextBox* mpTxtVal2;
	cWidgetLabel* mpLblVal3;
	cWidgetTextBox* mpTxtVal3;

	cWidgetCheckBox* mpChkFlag1;
	cWidgetCheckBox* mpChkFlag2;

	cWidgetLabel* mpLblColor;
	cWidgetFrame* mpFrmColorBorder;
	cWidgetFrame* mpFrmColorSwatch;
	cWidgetButton* mpBtnPickColor;

	cWidgetButton* mpBtnDupClip;
	cWidgetButton* mpBtnDelClip;

	cWidgetFrame* mpHpsPreviewFrame;
	cWidgetLabel* mpLblHpsPreviewTitle;
	cWidgetLabel* mpLblHpsPreviewBody;
};

//--------------------------------------------------------------------

#endif // HPL2_TOOLHUB_SCRIPT_EVENT_WORKSPACE_H
