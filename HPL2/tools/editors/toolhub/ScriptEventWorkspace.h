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

class cEventCamPath3DCallback;

class cScriptEventWorkspace
{
	friend class cEventCamPath3DCallback;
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
	bool IsPlaying() const { return mbPlaying; }
	void StopPlayback();
	void DeactivateLive3DPreview();
	int PushSubtitlesToLangEditor(bool abWriteDiskFile, bool abShowPopup);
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
	void UpdatePalListScrollbar();
	int HitTestPalCardList(float afGlobalY) const;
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
	float GetLaneHeight(int alLane) const;
	float GetLaneStride(int alLane) const;
	float GetTotalLanesHeight() const;
	float LaneToCanvasY(int alLane) const;
	int CanvasYToLane(float afLocalY) const;
	int HitTestLaneDivider(const cVector2f& avLocal) const;
	void BeginTrackRename(int alLane);
	void BeginMarkerRename(int alMarkerId);
	void CommitTrackRename(bool abSave);
	void OpenTrackColorPicker(int alLane);
	void GroupSelectedLanes();
	void UngroupSelectedLanes();
	bool IsLaneAudible(int alLane) const;
	bool IsLaneLocked(int alLane) const;
	void ToggleSoloActiveLane();
	void ToggleLockActiveLane();
	void ToggleLinkSelectedClips();
	void AddMarkerAtPlayhead();
	void JumpToAdjacentMarker(int alDir);
	void SetLoopRegionBound(bool abIsOut);
	void ApplyRippleShiftAfter(int alLane, float afAfterTime, float afDeltaSec, const std::set<int>& asetIgnoreIds);
	void ApplyTimeStretch(float afFactor);
	void OpenTimeStretchDialog();
	void CloseTimeStretchDialog();
	void LoadSnippetsLibrary();
	void SaveSnippetsLibrary();
	void SaveSelectionAsSnippet();
	void InsertSnippetAtPlayhead(int alSnippetIdx);
	void CopySelectedEnvPointValue();
	void PasteCopiedEnvPointValue();
	int HitTestMarkerOnRuler(const cVector2f& avLocal) const;
	int HitTestLoopHandleOnRuler(const cVector2f& avLocal) const; // 0=none, 1=in, 2=out
	void ShowToast(const tString& asMsg, float afDuration = 2.0f);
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
	void DrawActiveOverlaysOnMonitor(float afMonX, float afMonY, float afMonW, float afMonH, float afZ, bool& abOutHideCrosshair);
	cGuiGfxElement* GetOrCreateOverlayGfx(const tString& asStyleKey, const tString& asCustomFile = "");
	void DestroyOverlayGfxCache();
	void ExportFcOverlayPack();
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

	bool PillLoop_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PillLoop_OnDraw);
	bool PillLoop_OnMouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PillLoop_OnMouseDown);
	bool PillLoop_OnMouseMove(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PillLoop_OnMouseMove);

	bool PillLive3D_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PillLive3D_OnDraw);
	bool PillLive3D_OnMouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PillLive3D_OnMouseDown);
	bool PillLive3D_OnMouseMove(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PillLive3D_OnMouseMove);

	bool PillLantern_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PillLantern_OnDraw);
	bool PillLantern_OnMouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PillLantern_OnMouseDown);
	bool PillLantern_OnMouseMove(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PillLantern_OnMouseMove);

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

	bool PillAuto_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PillAuto_OnDraw);

	bool PillAuto_OnMouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PillAuto_OnMouseDown);

	bool PillAuto_OnMouseMove(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PillAuto_OnMouseMove);

	bool PillEnvSnap_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PillEnvSnap_OnDraw);

	bool PillEnvSnap_OnMouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PillEnvSnap_OnMouseDown);

	bool PillEnvSnap_OnMouseMove(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PillEnvSnap_OnMouseMove);

	bool PillRipple_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PillRipple_OnDraw);
	bool PillRipple_OnMouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PillRipple_OnMouseDown);
	bool PillRipple_OnMouseMove(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PillRipple_OnMouseMove);

	bool PillPreviewVol_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PillPreviewVol_OnDraw);
	bool PillPreviewVol_OnMouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PillPreviewVol_OnMouseDown);
	bool PillPreviewVol_OnMouseMove(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PillPreviewVol_OnMouseMove);
	bool PillPreviewVol_OnMouseUp(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PillPreviewVol_OnMouseUp);

	bool BtnAddMarker_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnAddMarker_Pressed);
	bool BtnStretch_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnStretch_Pressed);
	bool BtnSaveSnippet_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnSaveSnippet_Pressed);

	bool StretchModal_BtnPressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(StretchModal_BtnPressed);
	bool StretchModal_Close(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(StretchModal_Close);

	bool BtnSyncLang_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnSyncLang_Pressed);

	bool BtnCopyCall_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnCopyCall_Pressed);

	// Callbacks - Left palette & sequence settings
	bool PaletteFilter_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PaletteFilter_Pressed);

	bool PaletteCatCombo_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PaletteCatCombo_Changed);

	bool PalTagPill_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PalTagPill_OnDraw);

	bool PalTagPill_MouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PalTagPill_MouseDown);

	bool PalCardList_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PalCardList_OnDraw);

	bool PalCardList_MouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PalCardList_MouseDown);

	bool PalCardList_MouseMove(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PalCardList_MouseMove);

	bool PalCardList_MouseUp(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PalCardList_MouseUp);

	bool PalCardList_MouseDoubleClick(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PalCardList_MouseDoubleClick);

	bool PalCardList_MouseLeave(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PalCardList_MouseLeave);

	bool PalCardScroll_Move(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PalCardScroll_Move);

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

	bool Timeline_MouseDoubleClick(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Timeline_MouseDoubleClick);

	bool TrackRename_Enter(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(TrackRename_Enter);

	bool TrackRename_LostFocus(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(TrackRename_LostFocus);

	bool TrackRename_KeyPress(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(TrackRename_KeyPress);

	bool TrackColor_Callback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(TrackColor_Callback);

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

	bool BtnExportOverlayPack_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnExportOverlayPack_Pressed);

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
	std::set<int> msetSoloLanes;
	int mlPaletteTrackFilter; // -1 = All, 0..4 = specific track, 5 = Snippets
	bool mbShowFullPalTags;
	int mlSelectedPalIdx;
	int mlHoveredPalIdx;
	float mfPalListScrollY;
	bool mbUpdatingPalListScroll;
	cGuiGfxElement* mpPalTrackIcons[6];
	std::vector<eEventClipType> mvFilteredPaletteTypes;
	std::vector<cEventSnippet> mvSnippets;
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
		eDragMode_PanTimeline,
		eDragMode_ResizeLane,
		eDragMode_MoveMarker,
		eDragMode_LoopIn,
		eDragMode_LoopOut
	};
	eDragMode mDragMode;
	int mlDragClipId;
	int mlDragMarkerId;
	int mlRenamingMarkerId;
	int mlDragEnvPtIdx;
	int mlHoverEnvClipId;
	int mlHoverEnvPtIdx;
	bool mbShowAutomation;
	bool mbEnvSnapEnabled;
	bool mbRippleEdit;
	float mfMeterLevelL;
	float mfMeterLevelR;
	float mfMeterPeakHold;
	float mfMeterPeakTimer;
	float mfPreviewMasterVol;
	bool mbPreviewMuted;
	bool mbDragPreviewVol;
	std::map<int, float> mmapRippleOrigTimes; // downstream clipId -> origStart during Ripple drag/resize
	bool mbDragEnvUnlocked;
	float mfDragEnvPressX;
	float mfDragEnvPressY;
	int mlSelectedEnvClipId;
	int mlSelectedEnvPtIdx;
	bool mbHasCopiedEnvValue;
	float mfCopiedEnvValue;
	float mfEnvToastTimer;
	tString msEnvToastText;

	// Track customization, resizing & subtrack grouping state
	std::set<int> msetSelectedLanes;
	int mlLastClickedLane;
	int mlHoverResizeLane;
	int mlDragResizeLane;
	float mfDragResizeOrigH;
	int mlRenamingLane;
	int mlColorPickLane;
	cColor mTrackPickerColor;
	float mfDragStartMouseX;
	float mfDragStartMouseY;
	float mfDragOrigTime;
	float mfDragOrigDuration;
	int mlDragOrigLane;
	std::vector<cAudioEnvPoint> mvDragOrigEnvPoints;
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

	// Procedural & Custom Screen Overlay Texture Cache
	std::map<tString, iTexture*> mmapOverlayTex;
	std::map<tString, cGuiGfxElement*> mmapOverlayGfx;

	// Crisp Anti-Aliased SDF Circle & Ring Handles for Automation Points
	iTexture* mpEnvCircleTex;
	cGuiGfxElement* mpEnvCircleGfx;
	iTexture* mpEnvRingTex;
	cGuiGfxElement* mpEnvRingGfx;
	void EnsureEnvHandleGfx();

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
	struct sDoorSingleHinge
	{
		cVector3f mvLocalPivot;
		cVector3f mvPinDir;
		float mfNaturalSign;
		std::vector<tString> mvSubMeshNames;

		sDoorSingleHinge() : mvLocalPivot(0.0f), mvPinDir(0.0f, 1.0f, 0.0f), mfNaturalSign(1.0f) {}
	};
	struct sDoorHingeInfo
	{
		std::vector<sDoorSingleHinge> mvHinges;
		cVector3f mvFallbackPivot;
		cVector3f mvFallbackPinDir;
		float mfFallbackSign;
		bool mbValid;

		sDoorHingeInfo() : mvFallbackPivot(0.0f), mvFallbackPinDir(0.0f, 1.0f, 0.0f), mfFallbackSign(1.0f), mbValid(false) {}
	};
	sDoorHingeInfo GetDoorHingeInfo(iEntityWrapper* apEnt, cMeshEntity* apMesh);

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
	iRendererCallback* mpLive3DCamPathCallback;
	std::map<iLight*, sSavedLightState> mmapSavedPreviewLights;
	std::map<cMeshEntity*, sSavedEntityState> mmapSavedPreviewMeshes;
	std::map<cSubMeshEntity*, cMatrixf> mmapSavedPreviewSubMeshes;
	std::map<tString, sDoorHingeInfo> mmapDoorHingeCache;
	float mfLive3DAmbientTime;

	////////////////////////////////////////////////////////////////
	// Widgets
	cWidgetFrame* mpRoot;

	// Top bar
	cWidgetFrame* mpTopBar;
	cWidgetFrame* mpTopBarDiv;
	cWidgetFrame* mpTopBarRowDiv;
	cWidgetFrame* mpTopBarSep1;
	cWidgetFrame* mpTopBarSep2;
	cWidgetFrame* mpTopBarSep3;
	cWidgetLabel* mpLblSeq;
	cWidgetComboBox* mpCmbSeq;
	cWidgetButton* mpBtnNewSeq;
	cWidgetComboBox* mpCmbTemplate;
	cWidgetButton* mpBtnAddTemplate;
	cWidgetButton* mpBtnDelSeq;
	cWidgetButton* mpBtnPlayPause;
	cWidgetButton* mpBtnStop;
	cWidgetButton* mpBtnLoop;
	cWidgetFrame* mpPillLoop;
	cWidgetLabel* mpLblTimecode;
	cWidgetButton* mpBtnSplit;
	cWidgetButton* mpBtnSnap;
	cWidgetButton* mpBtnZoomOut;
	cWidgetButton* mpBtnZoomIn;
	cWidgetButton* mpBtnFit;
	cWidgetButton* mpBtnLive3D;
	cWidgetButton* mpBtnLantern;
	cWidgetFrame* mpPillLive3D;
	cWidgetFrame* mpPillLantern;
	cWidgetFrame* mpPillShowAuto;
	cWidgetFrame* mpPillEnvSnap;
	cWidgetFrame* mpPillRipple;
	cWidgetFrame* mpPillPreviewVol;
	cWidgetButton* mpBtnAddMarker;
	cWidgetButton* mpBtnStretch;
	cWidgetButton* mpBtnSyncLang;
	cWidgetButton* mpBtnCopyCall;

	// Time-Stretch Modal Popup
	bool mbCloseStretchDialogPending;
	cWidgetWindow* mpStretchWindow;
	cWidgetTextBox* mpTxtStretchFactor;
	cWidgetLabel* mpLblStretchInfo;
	cWidgetButton* mvBtnStretchChip[5];
	cWidgetButton* mpBtnStretchApply;
	cWidgetButton* mpBtnStretchCancel;

	// Left Column (Palette + Sequence Settings)
	cWidgetFrame* mpLeftPanel;
	cWidgetFrame* mpLeftDiv;
	cWidgetLabel* mpLblPaletteTitle;
	cWidgetComboBox* mpCmbPalFilter;
	cWidgetFrame* mpPillPalTagMode;
	cWidgetFrame* mpPalListCanvas;
	cWidgetSlider* mpPalListScroll;
	cWidgetButton* mpBtnPalFilter[7]; // Legacy unused
	cWidgetListBox* mpLstPalette;
	cWidgetButton* mpBtnAddClip;
	cWidgetButton* mpBtnSaveSnippet;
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
	cWidgetTextBox* mpTxtTrackRename;
	cWidgetSlider* mpVScrollBar;
	cWidgetSlider* mpHScrollBar;

	// Right Column (Clip Inspector)
	cWidgetFrame* mpRightPanel;
	cWidgetFrame* mpRightDiv;
	cWidgetFrame* mpInspTitleAccent;
	cWidgetFrame* mpInspTitleLine;
	cWidgetFrame* mpInspSecBar1;
	cWidgetLabel* mpInspSecLbl1;
	cWidgetFrame* mpInspSecLine1;
	cWidgetFrame* mpInspSecBar2;
	cWidgetLabel* mpInspSecLbl2;
	cWidgetFrame* mpInspSecLine2;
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
	cWidgetButton* mpBtnExportOverlayPack;

	cWidgetButton* mpBtnDupClip;
	cWidgetButton* mpBtnDelClip;

	cWidgetFrame* mpHpsPreviewFrame;
	cWidgetLabel* mpLblHpsPreviewTitle;
	cWidgetLabel* mpLblHpsPreviewBody;
};

//--------------------------------------------------------------------

#endif // HPL2_TOOLHUB_SCRIPT_EVENT_WORKSPACE_H
