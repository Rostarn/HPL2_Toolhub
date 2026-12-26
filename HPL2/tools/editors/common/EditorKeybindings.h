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

#ifndef HPL2_TOOLHUB_EDITOR_KEYBINDINGS_H
#define HPL2_TOOLHUB_EDITOR_KEYBINDINGS_H

#include "StdAfx.h"
using namespace hpl;

#include <vector>

//--------------------------------------------------------------------

enum eKeybindCategory
{
	eKeybindCat_LevelEditor = 0,
	eKeybindCat_ViewportTools,
	eKeybindCat_EventCreator,
	eKeybindCat_VisualNodes,

	eKeybindCat_LastEnum
};

enum eEditorKeyAction
{
	// Level Editor
	eKeyAct_Level_Save = 0,
	eKeyAct_Level_Undo,
	eKeyAct_Level_Redo,
	eKeyAct_Level_Clone,
	eKeyAct_Level_Delete,
	eKeyAct_Level_Compound,
	eKeyAct_Level_SnapToFloor,
	eKeyAct_Level_Search,
	eKeyAct_Level_PlayDev,
	eKeyAct_Level_Fullbright,

	// Viewport & Tools
	eKeyAct_View_Enlarge,
	eKeyAct_View_Focus,
	eKeyAct_View_ToggleGrid,
	eKeyAct_Tool_Translate,
	eKeyAct_Tool_Rotate,
	eKeyAct_Tool_Scale,
	eKeyAct_Place_RotCCW,
	eKeyAct_Place_RotCW,
	eKeyAct_Clip_Raise,
	eKeyAct_Clip_Lower,

	// Event Creator
	eKeyAct_Event_PlayPause,
	eKeyAct_Event_Rewind,
	eKeyAct_Event_Loop,
	eKeyAct_Event_Split,
	eKeyAct_Event_Fit,
	eKeyAct_Event_Duplicate,
	eKeyAct_Event_Delete,
	eKeyAct_Event_Undo,
	eKeyAct_Event_Redo,
	eKeyAct_Event_AddMarker,
	eKeyAct_Event_PrevMarker,
	eKeyAct_Event_NextMarker,
	eKeyAct_Event_SetLoopIn,
	eKeyAct_Event_SetLoopOut,
	eKeyAct_Event_ToggleRipple,
	eKeyAct_Event_LinkClips,
	eKeyAct_Event_SoloTrack,
	eKeyAct_Event_LockTrack,
	eKeyAct_Event_TimeStretch,
	eKeyAct_Event_SaveSnippet,

	// Visual Nodes
	eKeyAct_Node_QuickAdd,
	eKeyAct_Node_Group,
	eKeyAct_Node_Reroute,
	eKeyAct_Node_Fit,
	eKeyAct_Node_Duplicate,
	eKeyAct_Node_Delete,
	eKeyAct_Node_Undo,
	eKeyAct_Node_Redo,
	eKeyAct_Node_AutoLayout,
	eKeyAct_Node_AddNote,
	eKeyAct_Node_ToggleMinimap,
	eKeyAct_Node_ToggleDebug,
	eKeyAct_Node_NextIssue,
	eKeyAct_Node_AlignNodes,

	eKeyAct_LastEnum
};

//--------------------------------------------------------------------

struct cEditorKeyBinding
{
	eEditorKeyAction mAction;
	eKeybindCategory mCategory;
	const char* mpConfigKey;
	const char* mpDisplayName;
	int mlDefaultMods;
	eKey mDefaultKey;
	int mlMods;
	eKey mKey;
};

struct cRegisteredShortcutRef
{
	eEditorKeyAction mAction;
	cGuiGlobalShortcut* mpShortcut;
	cWidgetMenuItem* mpMenuItem;
	int mlExtraModMask; // Optional extra modifier (e.g. Shift+Q for 90-deg rotate mirrors Place_RotCCW!)
};

//--------------------------------------------------------------------

class cEditorKeybindings
{
public:
	static cEditorKeybindings& Get();

	int GetActionCount() const { return (int)eKeyAct_LastEnum; }
	const cEditorKeyBinding& GetBinding(eEditorKeyAction aAction) const;
	static const char* GetCategoryName(eKeybindCategory aCat);

	// Query active binding
	int GetModifiers(eEditorKeyAction aAction) const;
	eKey GetKey(eEditorKeyAction aAction) const;
	bool Matches(eEditorKeyAction aAction, const cKeyPress& aKeyPress) const;
	bool IsModifiedFromDefault(eEditorKeyAction aAction) const;

	// Live rebind & reset
	void SetBinding(eEditorKeyAction aAction, int alMods, eKey aKey);
	void ResetBinding(eEditorKeyAction aAction);
	void ResetAllToDefaults();

	// Conflict check within the same editor scope (-1 if no conflict)
	int FindConflict(eEditorKeyAction aAction, int alMods, eKey aKey) const;

	// Register live HPL2 shortcut pointers so SetBinding updates them instantly!
	void RegisterShortcut(eEditorKeyAction aAction, cGuiGlobalShortcut* apShortcut,
						  cWidgetMenuItem* apMenuItem = NULL, int alExtraModMask = 0);
	void UnregisterShortcut(cGuiGlobalShortcut* apShortcut);
	void UnregisterShortcutsForSet(cGuiSet* apSet);

	// Formatting & persistence
	static tString FormatKeyCombo(int alMods, eKey aKey);
	static tWString FormatKeyComboW(int alMods, eKey aKey);
	static bool IsModifierOnlyKey(eKey aKey);

	void LoadFromConfig(cConfigFile* apConfig);
	void SaveToConfig(cConfigFile* apConfig) const;

	bool ExportToFile(const tWString& asFilePath) const;
	bool ImportFromFile(const tWString& asFilePath, int* apOutLoadedCount = NULL);

protected:
	cEditorKeybindings();

	void SyncRegisteredShortcutsForAction(eEditorKeyAction aAction);

	cEditorKeyBinding mvBindings[eKeyAct_LastEnum];
	std::vector<cRegisteredShortcutRef> mvRegistered;
};

//--------------------------------------------------------------------

#endif // HPL2_TOOLHUB_EDITOR_KEYBINDINGS_H
