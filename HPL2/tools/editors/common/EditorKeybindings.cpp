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

#include "EditorKeybindings.h"

namespace
{
	static int CleanModifierMask(int alMods)
	{
		return alMods & (eKeyModifier_Ctrl | eKeyModifier_Shift | eKeyModifier_Alt);
	}

	static int GetConflictScope(eKeybindCategory aCat)
	{
		// Level Editor & Viewport/Tools share the Level Editor input scope;
		// Event Creator and Visual Nodes each have their own focused canvas scope.
		if(aCat == eKeybindCat_LevelEditor || aCat == eKeybindCat_ViewportTools) return 0;
		if(aCat == eKeybindCat_EventCreator) return 1;
		return 2;
	}

	static tString KeyCodeToName(eKey aKey)
	{
		if(aKey >= eKey_A && aKey <= eKey_Z)
		{
			tString s;
			s.push_back((char)('A' + ((int)aKey - (int)eKey_A)));
			return s;
		}
		if(aKey >= eKey_0 && aKey <= eKey_9)
		{
			tString s;
			s.push_back((char)('0' + ((int)aKey - (int)eKey_0)));
			return s;
		}
		if(aKey >= eKey_F1 && aKey <= eKey_F12)
			return "F" + cString::ToString((int)aKey - (int)eKey_F1 + 1);

		switch(aKey)
		{
		case eKey_Space:        return "Space";
		case eKey_Return:       return "Enter";
		case eKey_Tab:          return "Tab";
		case eKey_BackSpace:    return "Backspace";
		case eKey_Delete:       return "Delete";
		case eKey_Insert:       return "Insert";
		case eKey_Home:         return "Home";
		case eKey_End:          return "End";
		case eKey_PageUp:       return "PageUp";
		case eKey_PageDown:     return "PageDown";
		case eKey_Up:           return "Up";
		case eKey_Down:         return "Down";
		case eKey_Left:         return "Left";
		case eKey_Right:        return "Right";
		case eKey_Minus:        return "-";
		case eKey_Equals:       return "=";
		case eKey_LeftBracket:  return "[";
		case eKey_RightBracket: return "]";
		case eKey_Comma:        return ",";
		case eKey_Period:       return ".";
		case eKey_Slash:        return "/";
		case eKey_BackSlash:    return "\\";
		case eKey_SemiColon:    return ";";
		case eKey_Quote:        return "'";
		case eKey_BackQuote:    return "`";
		case eKey_KP_0:         return "Num0";
		case eKey_KP_1:         return "Num1";
		case eKey_KP_2:         return "Num2";
		case eKey_KP_3:         return "Num3";
		case eKey_KP_4:         return "Num4";
		case eKey_KP_5:         return "Num5";
		case eKey_KP_6:         return "Num6";
		case eKey_KP_7:         return "Num7";
		case eKey_KP_8:         return "Num8";
		case eKey_KP_9:         return "Num9";
		case eKey_KP_Plus:      return "Num+";
		case eKey_KP_Minus:     return "Num-";
		case eKey_KP_Multiply:  return "Num*";
		case eKey_KP_Divide:    return "Num/";
		case eKey_None:         return "(Unbound)";
		default:                return "Key" + cString::ToString((int)aKey);
		}
	}
}

//--------------------------------------------------------------------

cEditorKeybindings& cEditorKeybindings::Get()
{
	static cEditorKeybindings sInstance;
	return sInstance;
}

cEditorKeybindings::cEditorKeybindings()
{
	auto Def = [&](eEditorKeyAction aAct, eKeybindCategory aCat, const char* apKey, const char* apName, int alMods, eKey aKey)
	{
		cEditorKeyBinding& b = mvBindings[(int)aAct];
		b.mAction = aAct;
		b.mCategory = aCat;
		b.mpConfigKey = apKey;
		b.mpDisplayName = apName;
		b.mlDefaultMods = CleanModifierMask(alMods);
		b.mDefaultKey = aKey;
		b.mlMods = b.mlDefaultMods;
		b.mKey = b.mDefaultKey;
	};

	// 1. Level Editor
	Def(eKeyAct_Level_Save,        eKeybindCat_LevelEditor, "level_save",       "Save Map",                  eKeyModifier_Ctrl, eKey_S);
	Def(eKeyAct_Level_Undo,        eKeybindCat_LevelEditor, "level_undo",       "Undo",                      eKeyModifier_Ctrl, eKey_Z);
	Def(eKeyAct_Level_Redo,        eKeybindCat_LevelEditor, "level_redo",       "Redo",                      eKeyModifier_Ctrl, eKey_Y);
	Def(eKeyAct_Level_Clone,       eKeybindCat_LevelEditor, "level_clone",      "Clone / Duplicate",         eKeyModifier_Ctrl, eKey_D);
	Def(eKeyAct_Level_Delete,      eKeybindCat_LevelEditor, "level_delete",     "Delete Selection",          eKeyModifier_None, eKey_Delete);
	Def(eKeyAct_Level_Compound,    eKeybindCat_LevelEditor, "level_compound",   "Create Compound Object",    eKeyModifier_None, eKey_B);
	Def(eKeyAct_Level_SnapToFloor, eKeybindCat_LevelEditor, "level_snap_floor", "Snap Selection to Floor",   eKeyModifier_None, eKey_End);
	Def(eKeyAct_Level_Search,      eKeybindCat_LevelEditor, "level_search",     "Find Objects",              eKeyModifier_Ctrl, eKey_F);
	Def(eKeyAct_Level_PlayDev,     eKeybindCat_LevelEditor, "level_play_dev",   "Play Map in Dev Mode",      eKeyModifier_None, eKey_F5);
	Def(eKeyAct_Level_Fullbright,  eKeybindCat_LevelEditor, "level_fullbright", "Fullbright Builder Mode",   eKeyModifier_None, eKey_F8);

	// 2. Viewport & Tools
	Def(eKeyAct_View_Enlarge,      eKeybindCat_ViewportTools, "view_enlarge",   "Enlarge Active Viewport",   eKeyModifier_None, eKey_Space);
	Def(eKeyAct_View_Focus,        eKeybindCat_ViewportTools, "view_focus",     "Focus Camera on Selection", eKeyModifier_None, eKey_F);
	Def(eKeyAct_View_ToggleGrid,   eKeybindCat_ViewportTools, "view_grid",      "Toggle Viewport Grid",      eKeyModifier_None, eKey_G);
	Def(eKeyAct_Tool_Translate,    eKeybindCat_ViewportTools, "tool_translate", "Select Tool: Translate",    eKeyModifier_None, eKey_Q);
	Def(eKeyAct_Tool_Rotate,       eKeybindCat_ViewportTools, "tool_rotate",    "Select Tool: Rotate",       eKeyModifier_None, eKey_W);
	Def(eKeyAct_Tool_Scale,        eKeybindCat_ViewportTools, "tool_scale",     "Select Tool: Scale",        eKeyModifier_None, eKey_E);
	Def(eKeyAct_Place_RotCCW,      eKeybindCat_ViewportTools, "place_rot_ccw",  "Placement: Rotate Left",    eKeyModifier_None, eKey_Q);
	Def(eKeyAct_Place_RotCW,       eKeybindCat_ViewportTools, "place_rot_cw",   "Placement: Rotate Right",   eKeyModifier_None, eKey_W);
	Def(eKeyAct_Clip_Raise,        eKeybindCat_ViewportTools, "clip_raise",     "Clip Plane: Move Up",       eKeyModifier_None, eKey_O);
	Def(eKeyAct_Clip_Lower,        eKeybindCat_ViewportTools, "clip_lower",     "Clip Plane: Move Down",     eKeyModifier_None, eKey_L);

	// 3. Event Creator
	Def(eKeyAct_Event_PlayPause,   eKeybindCat_EventCreator, "ev_play",         "Play / Pause Preview",      eKeyModifier_None, eKey_Space);
	Def(eKeyAct_Event_Rewind,      eKeybindCat_EventCreator, "ev_rewind",       "Rewind to 0.00s",           eKeyModifier_None, eKey_Home);
	Def(eKeyAct_Event_Loop,        eKeybindCat_EventCreator, "ev_loop",         "Toggle Loop Playback",      eKeyModifier_None, eKey_L);
	Def(eKeyAct_Event_Split,       eKeybindCat_EventCreator, "ev_split",        "Split / Razor Clip",        eKeyModifier_None, eKey_S);
	Def(eKeyAct_Event_Fit,         eKeybindCat_EventCreator, "ev_fit",          "Fit Sequence to View",      eKeyModifier_None, eKey_F);
	Def(eKeyAct_Event_Duplicate,   eKeybindCat_EventCreator, "ev_dup",          "Duplicate Selected Clips",  eKeyModifier_Ctrl, eKey_D);
	Def(eKeyAct_Event_Delete,      eKeybindCat_EventCreator, "ev_del",          "Delete Selected Clips",     eKeyModifier_None, eKey_Delete);
	Def(eKeyAct_Event_Undo,        eKeybindCat_EventCreator, "ev_undo",         "Undo Timeline Edit",        eKeyModifier_Ctrl, eKey_Z);
	Def(eKeyAct_Event_Redo,        eKeybindCat_EventCreator, "ev_redo",         "Redo Timeline Edit",        eKeyModifier_Ctrl, eKey_Y);
	Def(eKeyAct_Event_AddMarker,   eKeybindCat_EventCreator, "ev_marker_add",   "Add Cue Marker",            eKeyModifier_None, eKey_M);
	Def(eKeyAct_Event_PrevMarker,  eKeybindCat_EventCreator, "ev_marker_prev",  "Jump to Previous Marker",   eKeyModifier_None, eKey_LeftBracket);
	Def(eKeyAct_Event_NextMarker,  eKeybindCat_EventCreator, "ev_marker_next",  "Jump to Next Marker",       eKeyModifier_None, eKey_RightBracket);
	Def(eKeyAct_Event_SetLoopIn,   eKeybindCat_EventCreator, "ev_loop_in",      "Set Loop Region In",        eKeyModifier_None, eKey_I);
	Def(eKeyAct_Event_SetLoopOut,  eKeybindCat_EventCreator, "ev_loop_out",     "Set Loop Region Out",       eKeyModifier_None, eKey_O);
	Def(eKeyAct_Event_ToggleRipple,eKeybindCat_EventCreator, "ev_ripple",       "Toggle Ripple Edit Mode",   eKeyModifier_None, eKey_R);
	Def(eKeyAct_Event_LinkClips,   eKeybindCat_EventCreator, "ev_link_clips",   "Link / Unlink Clips",       eKeyModifier_Ctrl, eKey_L);
	Def(eKeyAct_Event_SoloTrack,   eKeybindCat_EventCreator, "ev_solo_track",   "Solo / Unsolo Active Track",eKeyModifier_Alt,  eKey_S);
	Def(eKeyAct_Event_LockTrack,   eKeybindCat_EventCreator, "ev_lock_track",   "Lock / Unlock Active Track",eKeyModifier_Alt,  eKey_L);
	Def(eKeyAct_Event_TimeStretch, eKeybindCat_EventCreator, "ev_time_stretch", "Time-Stretch Selection",    eKeyModifier_Ctrl, eKey_T);
	Def(eKeyAct_Event_SaveSnippet, eKeybindCat_EventCreator, "ev_save_snippet", "Save Selection as Snippet", eKeyModifier_Alt,  eKey_P);

	// 4. Visual Nodes
	Def(eKeyAct_Node_QuickAdd,     eKeybindCat_VisualNodes, "node_quick_add",   "Quick-Add Node Menu",       eKeyModifier_Shift, eKey_A);
	Def(eKeyAct_Node_Group,        eKeybindCat_VisualNodes, "node_group",       "Group Selected Nodes",      eKeyModifier_Ctrl,  eKey_G);
	Def(eKeyAct_Node_Reroute,      eKeybindCat_VisualNodes, "node_reroute",     "Insert Reroute Dot",        eKeyModifier_None,  eKey_R);
	Def(eKeyAct_Node_Fit,          eKeybindCat_VisualNodes, "node_fit",         "Fit Graph to View",         eKeyModifier_None,  eKey_F);
	Def(eKeyAct_Node_Duplicate,    eKeybindCat_VisualNodes, "node_dup",         "Duplicate Selected Nodes",  eKeyModifier_Ctrl,  eKey_D);
	Def(eKeyAct_Node_Delete,       eKeybindCat_VisualNodes, "node_del",         "Delete Selected Nodes",     eKeyModifier_None,  eKey_Delete);
	Def(eKeyAct_Node_Undo,         eKeybindCat_VisualNodes, "node_undo",        "Undo Graph Edit",           eKeyModifier_Ctrl,  eKey_Z);
	Def(eKeyAct_Node_Redo,         eKeybindCat_VisualNodes, "node_redo",        "Redo Graph Edit",           eKeyModifier_Ctrl,  eKey_Y);
	Def(eKeyAct_Node_AutoLayout,   eKeybindCat_VisualNodes, "node_auto_layout", "Auto-Arrange Graph",        eKeyModifier_Ctrl | eKeyModifier_Shift, eKey_L);
	Def(eKeyAct_Node_AddNote,      eKeybindCat_VisualNodes, "node_add_note",    "Add Sticky Comment Note",   eKeyModifier_None,  eKey_N);
	Def(eKeyAct_Node_ToggleMinimap,eKeybindCat_VisualNodes, "node_minimap",     "Toggle Canvas Minimap",     eKeyModifier_None,  eKey_M);
	Def(eKeyAct_Node_ToggleDebug,  eKeybindCat_VisualNodes, "node_debug_trace", "Toggle Debug Trace Mode",   eKeyModifier_Alt,   eKey_D);
	Def(eKeyAct_Node_NextIssue,    eKeybindCat_VisualNodes, "node_next_issue",  "Jump to Next Graph Issue",  eKeyModifier_None,  eKey_F8);
	Def(eKeyAct_Node_AlignNodes,   eKeybindCat_VisualNodes, "node_align",       "Align Selected Nodes",      eKeyModifier_Alt,   eKey_A);
}

const cEditorKeyBinding& cEditorKeybindings::GetBinding(eEditorKeyAction aAction) const
{
	int idx = cMath::Clamp((int)aAction, 0, (int)eKeyAct_LastEnum - 1);
	return mvBindings[idx];
}

const char* cEditorKeybindings::GetCategoryName(eKeybindCategory aCat)
{
	switch(aCat)
	{
	case eKeybindCat_LevelEditor:   return "Level Editor";
	case eKeybindCat_ViewportTools: return "Viewport & Tools";
	case eKeybindCat_EventCreator:  return "Event Creator";
	case eKeybindCat_VisualNodes:   return "Visual Nodes";
	default:                        return "General";
	}
}

int cEditorKeybindings::GetModifiers(eEditorKeyAction aAction) const
{
	return GetBinding(aAction).mlMods;
}

eKey cEditorKeybindings::GetKey(eEditorKeyAction aAction) const
{
	return GetBinding(aAction).mKey;
}

bool cEditorKeybindings::Matches(eEditorKeyAction aAction, const cKeyPress& aKeyPress) const
{
	const cEditorKeyBinding& b = GetBinding(aAction);
	if(b.mKey == eKey_None) return false;
	return aKeyPress.mKey == b.mKey && CleanModifierMask(aKeyPress.mlModifier) == b.mlMods;
}

bool cEditorKeybindings::IsModifiedFromDefault(eEditorKeyAction aAction) const
{
	const cEditorKeyBinding& b = GetBinding(aAction);
	return b.mlMods != b.mlDefaultMods || b.mKey != b.mDefaultKey;
}

void cEditorKeybindings::SetBinding(eEditorKeyAction aAction, int alMods, eKey aKey)
{
	int idx = (int)aAction;
	if(idx < 0 || idx >= (int)eKeyAct_LastEnum) return;
	mvBindings[idx].mlMods = CleanModifierMask(alMods);
	mvBindings[idx].mKey = aKey;
	SyncRegisteredShortcutsForAction(aAction);
}

void cEditorKeybindings::ResetBinding(eEditorKeyAction aAction)
{
	int idx = (int)aAction;
	if(idx < 0 || idx >= (int)eKeyAct_LastEnum) return;
	mvBindings[idx].mlMods = mvBindings[idx].mlDefaultMods;
	mvBindings[idx].mKey = mvBindings[idx].mDefaultKey;
	SyncRegisteredShortcutsForAction(aAction);
}

void cEditorKeybindings::ResetAllToDefaults()
{
	for(int i = 0; i < (int)eKeyAct_LastEnum; ++i)
	{
		mvBindings[i].mlMods = mvBindings[i].mlDefaultMods;
		mvBindings[i].mKey = mvBindings[i].mDefaultKey;
		SyncRegisteredShortcutsForAction((eEditorKeyAction)i);
	}
}

int cEditorKeybindings::FindConflict(eEditorKeyAction aAction, int alMods, eKey aKey) const
{
	if(aKey == eKey_None) return -1;
	int lCleanMods = CleanModifierMask(alMods);
	int lScope = GetConflictScope(GetBinding(aAction).mCategory);

	// Note: Select tools (Q/W) and Placement rotate (Q/W) are mutually exclusive modes (never active simultaneously)
	auto AreMutuallyExclusive = [](eEditorKeyAction a, eEditorKeyAction b) -> bool
	{
		bool aPlace = (a == eKeyAct_Place_RotCCW || a == eKeyAct_Place_RotCW);
		bool bPlace = (b == eKeyAct_Place_RotCCW || b == eKeyAct_Place_RotCW);
		bool aTool  = (a == eKeyAct_Tool_Translate || a == eKeyAct_Tool_Rotate || a == eKeyAct_Tool_Scale);
		bool bTool  = (b == eKeyAct_Tool_Translate || b == eKeyAct_Tool_Rotate || b == eKeyAct_Tool_Scale);
		return (aPlace && bTool) || (bPlace && aTool);
	};

	for(int i = 0; i < (int)eKeyAct_LastEnum; ++i)
	{
		if(i == (int)aAction) continue;
		if(GetConflictScope(mvBindings[i].mCategory) != lScope) continue;
		if(AreMutuallyExclusive(aAction, (eEditorKeyAction)i)) continue;
		if(mvBindings[i].mKey == aKey && mvBindings[i].mlMods == lCleanMods)
			return i;
	}
	return -1;
}

void cEditorKeybindings::RegisterShortcut(eEditorKeyAction aAction, cGuiGlobalShortcut* apShortcut,
										  cWidgetMenuItem* apMenuItem, int alExtraModMask)
{
	if(apShortcut == NULL) return;
	// Deduplicate if re-registered
	UnregisterShortcut(apShortcut);

	cRegisteredShortcutRef ref;
	ref.mAction = aAction;
	ref.mpShortcut = apShortcut;
	ref.mpMenuItem = apMenuItem;
	ref.mlExtraModMask = CleanModifierMask(alExtraModMask);
	mvRegistered.push_back(ref);

	// Apply current binding immediately in case config loaded before editor widgets were built!
	const cEditorKeyBinding& b = GetBinding(aAction);
	apShortcut->SetKey(b.mKey == eKey_None ? eKeyModifier_None : (b.mlMods | ref.mlExtraModMask), b.mKey);
	if(apMenuItem)
		apMenuItem->RefreshShortcutText();
}

void cEditorKeybindings::UnregisterShortcut(cGuiGlobalShortcut* apShortcut)
{
	if(apShortcut == NULL) return;
	for(int i = (int)mvRegistered.size() - 1; i >= 0; --i)
	{
		if(mvRegistered[i].mpShortcut == apShortcut)
			mvRegistered.erase(mvRegistered.begin() + i);
	}
}

void cEditorKeybindings::UnregisterShortcutsForSet(cGuiSet* apSet)
{
	if(apSet == NULL) return;
	for(int i = (int)mvRegistered.size() - 1; i >= 0; --i)
	{
		cGuiGlobalShortcut* pSc = mvRegistered[i].mpShortcut;
		if(pSc == NULL || pSc->GetWidget() == NULL || pSc->GetWidget()->GetSet() == apSet)
			mvRegistered.erase(mvRegistered.begin() + i);
	}
}

void cEditorKeybindings::SyncRegisteredShortcutsForAction(eEditorKeyAction aAction)
{
	const cEditorKeyBinding& b = GetBinding(aAction);
	for(size_t i = 0; i < mvRegistered.size(); ++i)
	{
		if(mvRegistered[i].mAction == aAction && mvRegistered[i].mpShortcut)
		{
			mvRegistered[i].mpShortcut->SetKey(b.mKey == eKey_None ? eKeyModifier_None : (b.mlMods | mvRegistered[i].mlExtraModMask), b.mKey);
			if(mvRegistered[i].mpMenuItem)
				mvRegistered[i].mpMenuItem->RefreshShortcutText();
		}
	}
}

bool cEditorKeybindings::IsModifierOnlyKey(eKey aKey)
{
	return aKey == eKey_None ||
		   aKey == eKey_LeftCtrl || aKey == eKey_RightCtrl ||
		   aKey == eKey_LeftShift || aKey == eKey_RightShift ||
		   aKey == eKey_LeftAlt || aKey == eKey_RightAlt ||
		   aKey == eKey_LeftSuper || aKey == eKey_RightSuper;
}

tString cEditorKeybindings::FormatKeyCombo(int alMods, eKey aKey)
{
	if(aKey == eKey_None) return "(Unbound)";
	tString s;
	if(alMods & eKeyModifier_Ctrl)  s += "Ctrl+";
	if(alMods & eKeyModifier_Shift) s += "Shift+";
	if(alMods & eKeyModifier_Alt)   s += "Alt+";
	s += KeyCodeToName(aKey);
	return s;
}

tWString cEditorKeybindings::FormatKeyComboW(int alMods, eKey aKey)
{
	return cString::To16Char(FormatKeyCombo(alMods, aKey));
}

void cEditorKeybindings::LoadFromConfig(cConfigFile* apConfig)
{
	if(apConfig == NULL) return;
	for(int i = 0; i < (int)eKeyAct_LastEnum; ++i)
	{
		cEditorKeyBinding& b = mvBindings[i];
		int lKey = apConfig->GetInt("Keybindings", tString(b.mpConfigKey) + "_key", (int)b.mDefaultKey);
		int lMod = apConfig->GetInt("Keybindings", tString(b.mpConfigKey) + "_mod", b.mlDefaultMods);
		if(lKey < 0 || lKey >= (int)eKey_LastEnum) lKey = (int)b.mDefaultKey;
		b.mKey = (eKey)lKey;
		b.mlMods = CleanModifierMask(lMod);
		SyncRegisteredShortcutsForAction((eEditorKeyAction)i);
	}
}

void cEditorKeybindings::SaveToConfig(cConfigFile* apConfig) const
{
	if(apConfig == NULL) return;
	for(int i = 0; i < (int)eKeyAct_LastEnum; ++i)
	{
		const cEditorKeyBinding& b = mvBindings[i];
		apConfig->SetInt("Keybindings", tString(b.mpConfigKey) + "_key", (int)b.mKey);
		apConfig->SetInt("Keybindings", tString(b.mpConfigKey) + "_mod", b.mlMods);
	}
}

bool cEditorKeybindings::ExportToFile(const tWString& asFilePath) const
{
	if(asFilePath.empty()) return false;
	tWString sPath = asFilePath;
	if(cString::ToLowerCaseW(cString::GetFileExtW(sPath)) != _W("cfg"))
		sPath += _W(".cfg");

	cConfigFile cfg(sPath);
	cfg.SetString("Meta", "Format", "HPL2_Toolhub_Keybindings");
	cfg.SetInt("Meta", "Version", 1);
	SaveToConfig(&cfg);
	return cfg.Save();
}

bool cEditorKeybindings::ImportFromFile(const tWString& asFilePath, int* apOutLoadedCount)
{
	if(apOutLoadedCount) *apOutLoadedCount = 0;
	if(asFilePath.empty() || !cPlatform::FileExists(asFilePath)) return false;

	cConfigFile cfg(asFilePath);
	if(!cfg.Load()) return false;

	int lLoaded = 0;
	for(int i = 0; i < (int)eKeyAct_LastEnum; ++i)
	{
		const cEditorKeyBinding& b = mvBindings[i];
		int lKey = cfg.GetInt("Keybindings", tString(b.mpConfigKey) + "_key", -999);
		int lMod = cfg.GetInt("Keybindings", tString(b.mpConfigKey) + "_mod", -999);
		if(lKey != -999 && lKey >= 0 && lKey < (int)eKey_LastEnum)
		{
			int lSafeMod = (lMod == -999) ? b.mlDefaultMods : CleanModifierMask(lMod);
			SetBinding((eEditorKeyAction)i, lSafeMod, (eKey)lKey);
			++lLoaded;
		}
	}

	if(apOutLoadedCount) *apOutLoadedCount = lLoaded;
	return lLoaded > 0;
}
