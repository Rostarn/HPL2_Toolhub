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

#include "ScriptNodeGraph.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

//--------------------------------------------------------------------

namespace
{
	static const char* kMetaBegin        = "/* @TOOLHUB_NODES_BEGIN";
	static const char* kMetaEnd          = "@TOOLHUB_NODES_END */";
	static const char* kNodesRegionTag   = "// >>> TOOLHUB_NODES_CODE_BEGIN";
	static const char* kNodesRegionBegin = "// >>> TOOLHUB_NODES_CODE_BEGIN (auto-managed by Visual Nodes - write manual code outside this block)";
	static const char* kNodesRegionEnd   = "// <<< TOOLHUB_NODES_CODE_END";

	static cScriptNodeParamDef MakeParam(const char* asKey, const char* asLabel, eScriptParamKind aKind,
										 const char* asDefault, const char* asEnum = "")
	{
		cScriptNodeParamDef p;
		p.msKey = asKey;
		p.msLabel = asLabel;
		p.mKind = aKind;
		p.msDefaultValue = asDefault;
		p.msEnumOptions = asEnum;
		return p;
	}

	static cScriptNodeDef MakeEventDef(const char* asType, const char* asTitle, const char* asDesc,
									   const std::vector<cScriptNodeParamDef>& avParams)
	{
		cScriptNodeDef d;
		d.msTypeId = asType;
		d.msTitle = asTitle;
		d.msDescription = asDesc;
		d.mCategory = eScriptNodeCat_Events;
		d.mbIsEvent = true;
		d.mvOutPinLabels.push_back("Do");
		d.mvParams = avParams;
		return d;
	}

	static cScriptNodeDef MakeActionDef(const char* asType, const char* asTitle, const char* asDesc,
										eScriptNodeCategory aCat,
										const std::vector<cScriptNodeParamDef>& avParams,
										const std::vector<tString>& avOutPins = std::vector<tString>())
	{
		cScriptNodeDef d;
		d.msTypeId = asType;
		d.msTitle = asTitle;
		d.msDescription = asDesc;
		d.mCategory = aCat;
		d.mbIsEvent = false;
		if(avOutPins.empty())
			d.mvOutPinLabels.push_back("Next");
		else
			d.mvOutPinLabels = avOutPins;
		d.mvParams = avParams;
		return d;
	}

	static std::vector<cScriptNodeDef> BuildCatalog()
	{
		std::vector<cScriptNodeDef> v;
		v.reserve(60);

		// ================================================================
		// 1. EVENTS & TRIGGERS
		// ================================================================
		v.push_back(MakeEventDef("OnStart", "On Map Start",
			"Runs once the very first time the player loads this map.",
			{}));

		v.push_back(MakeEventDef("OnEnter", "On Map Enter",
			"Runs every time the player enters this map.",
			{}));

		v.push_back(MakeEventDef("OnLeave", "On Map Leave",
			"Runs whenever the player leaves this map.",
			{}));

		v.push_back(MakeEventDef("OnPlayerCollide", "On Player Collide Area",
			"Triggers when the Player enters or leaves a Script Area.",
			{
				MakeParam("area", "Area / Entity", eScriptParam_MapArea, "ScriptArea_1"),
				MakeParam("delete_on_collide", "Trigger Once", eScriptParam_Bool, "true"),
				MakeParam("states", "Trigger On", eScriptParam_Enum, "1", "1 (Enter)|-1 (Leave)|0 (Both)")
			}));

		v.push_back(MakeEventDef("OnEntityCollide", "On Entity Collide",
			"Triggers when one entity collides with another entity or area.",
			{
				MakeParam("parent", "Entity A", eScriptParam_MapEntity, "object_1"),
				MakeParam("child", "Entity / Area B", eScriptParam_MapAny, "ScriptArea_1"),
				MakeParam("delete_on_collide", "Trigger Once", eScriptParam_Bool, "true"),
				MakeParam("states", "Trigger On", eScriptParam_Enum, "1", "1 (Enter)|-1 (Leave)|0 (Both)")
			}));

		v.push_back(MakeEventDef("OnUseItem", "On Use Item On Entity",
			"Triggers when the player uses an inventory item (e.g. a key) on a target entity (e.g. a door).",
			{
				MakeParam("item", "Item / Key", eScriptParam_MapEntity, "key_1"),
				MakeParam("entity", "Target Entity", eScriptParam_MapEntity, "mansion_door_1"),
				MakeParam("auto_destroy", "Consume Item", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeEventDef("OnInteract", "On Player Interact",
			"Triggers when the player clicks/interacts with an entity or area.",
			{
				MakeParam("entity", "Entity / Area", eScriptParam_MapAny, "mansion_door_1"),
				MakeParam("remove_on_interact", "Trigger Once", eScriptParam_Bool, "false")
			}));

		v.push_back(MakeEventDef("OnPickup", "On Item Pickup",
			"Triggers when the player picks up a key, note, or item entity.",
			{
				MakeParam("entity", "Item Entity", eScriptParam_MapEntity, "key_1")
			}));

		v.push_back(MakeEventDef("OnLookAt", "On Player Look At",
			"Triggers when the player looks directly at an entity or area.",
			{
				MakeParam("entity", "Target Entity / Area", eScriptParam_MapAny, "ScriptArea_Look_1"),
				MakeParam("remove_when_looked", "Trigger Once", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeEventDef("OnConnectionState", "On Lever / Wheel State",
			"Triggers when a lever, wheel, or button reaches its min (-1) or max (+1) state.",
			{
				MakeParam("entity", "Lever / Wheel", eScriptParam_MapEntity, "lever_1"),
				MakeParam("target_state", "Match State", eScriptParam_Enum, "1", "1 (Max / Pulled)|-1 (Min)|0 (Any)")
			}));

		v.push_back(MakeEventDef("OnTimer", "On Custom Timer",
			"Named timer callback that can be started with a 'Start Timer' node.",
			{
				MakeParam("func_name", "Callback Name", eScriptParam_String, "OnMyTimer")
			}));

		v.push_back(MakeEventDef("OnCombineItems", "On Combine Two Items",
			"Triggers when the player combines two items in the inventory (AddCombineCallback).",
			{
				MakeParam("item_a", "Item A", eScriptParam_MapEntity, "item_a"),
				MakeParam("item_b", "Item B", eScriptParam_MapEntity, "item_b"),
				MakeParam("auto_destroy", "Trigger Once", eScriptParam_Bool, "true")
			}));

		{
			cScriptNodeDef d = MakeEventDef("OnLanternLit", "On Lantern Lit / Unlit",
				"Triggers whenever the player turns their lantern on or off (SetLanternLitCallback).",
				{});
			d.mvOutPinLabels.clear();
			d.mvOutPinLabels.push_back("On Lit");
			d.mvOutPinLabels.push_back("On Unlit");
			v.push_back(d);
		}

		v.push_back(MakeEventDef("OnEffectVoiceOver", "On Effect Voices Done",
			"Triggers once all queued AddEffectVoice dialogue lines finish playing (SetEffectVoiceOverCallback).",
			{}));

		v.push_back(MakeEventDef("OnMultiSliderState", "On MultiSlider State",
			"Triggers whenever a MultiSlider entity changes state (SetMultiSliderCallback).",
			{
				MakeParam("entity", "MultiSlider Entity", eScriptParam_MapEntity, "multislider_1"),
				MakeParam("target_state", "Match State (-99=Any)", eScriptParam_Int, "-99")
			}));

		// ================================================================
		// 1b. PLAYER & LANTERN
		// ================================================================
		v.push_back(MakeActionDef("TeleportPlayer", "Teleport Player",
			"Instantly teleports the player to a PlayerStartArea in the current map (TeleportPlayer).",
			eScriptNodeCat_Player,
			{
				MakeParam("start_pos", "PlayerStartArea", eScriptParam_MapArea, "PlayerStartArea_1")
			}));

		v.push_back(MakeActionDef("SetPlayerPos", "Set Player Position (XYZ)",
			"Sets the player's exact world XYZ coordinates (SetPlayerPos).",
			eScriptNodeCat_Player,
			{
				MakeParam("x", "Pos X", eScriptParam_Float, "0.0"),
				MakeParam("y", "Pos Y", eScriptParam_Float, "1.0"),
				MakeParam("z", "Pos Z", eScriptParam_Float, "0.0")
			}));

		v.push_back(MakeActionDef("SetPlayerCrouching", "Set Player Crouching",
			"Forces the player to crouch or stand up (SetPlayerCrouching).",
			eScriptNodeCat_Player,
			{
				MakeParam("crouch", "Crouching", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("ChangePlayerStateToNormal", "Reset Player State to Normal",
			"Cancels any active grab/climb/ladder state and returns the player to normal control.",
			eScriptNodeCat_Player,
			{}));

		v.push_back(MakeActionDef("AddPlayerBodyForce", "Add Player Body Force",
			"Pushes the player's body with an XYZ physics force (AddPlayerBodyForce).",
			eScriptNodeCat_Player,
			{
				MakeParam("x", "Force X", eScriptParam_Float, "0.0"),
				MakeParam("y", "Force Y", eScriptParam_Float, "0.0"),
				MakeParam("z", "Force Z", eScriptParam_Float, "5000.0"),
				MakeParam("local", "Use Local Coords", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("MovePlayerForward", "Move Player Forward",
			"Pushes the player forward by an amount (great inside repeating cutscene timers).",
			eScriptNodeCat_Player,
			{
				MakeParam("amount", "Forward Amount", eScriptParam_Float, "1.0")
			}));

		v.push_back(MakeActionDef("ShowPlayerCrossHairIcons", "Show / Hide Crosshair",
			"Shows or hides the player's center crosshair and interaction icons.",
			eScriptNodeCat_Player,
			{
				MakeParam("show", "Show Crosshair", eScriptParam_Bool, "false")
			}));

		v.push_back(MakeActionDef("SetPlayerHealth", "Set Player Health",
			"Sets the player's health directly (0-100).",
			eScriptNodeCat_Player,
			{
				MakeParam("health", "Health (0-100)", eScriptParam_Float, "100.0")
			}));

		v.push_back(MakeActionDef("AddPlayerHealth", "Add Player Health",
			"Adds or subtracts health from the player.",
			eScriptNodeCat_Player,
			{
				MakeParam("health", "Delta Health", eScriptParam_Float, "25.0")
			}));

		v.push_back(MakeActionDef("GivePlayerDamage", "Give Player Damage",
			"Damages the player with BloodSplat, Claws, or Slash effect and optional head spin / lethal flag.",
			eScriptNodeCat_Player,
			{
				MakeParam("amount", "Damage Amount", eScriptParam_Float, "25.0"),
				MakeParam("type", "Effect Type", eScriptParam_Enum, "BloodSplat", "BloodSplat|Claws|Slash"),
				MakeParam("spin_head", "Spin Head", eScriptParam_Bool, "true"),
				MakeParam("lethal", "Can Kill Player", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("SetPlayerSanity", "Set Player Sanity",
			"Sets the player's sanity directly (0-100).",
			eScriptNodeCat_Player,
			{
				MakeParam("sanity", "Sanity (0-100)", eScriptParam_Float, "100.0")
			}));

		v.push_back(MakeActionDef("AddPlayerSanity", "Add Player Sanity",
			"Adds or subtracts sanity without triggering the hit effect.",
			eScriptNodeCat_Player,
			{
				MakeParam("sanity", "Delta Sanity", eScriptParam_Float, "-15.0")
			}));

		v.push_back(MakeActionDef("SetSanityDrainDisabled", "Disable Sanity Drain",
			"Disables or re-enables automatic darkness/monster sanity drain.",
			eScriptNodeCat_Player,
			{
				MakeParam("disabled", "Disable Drain", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("SetPlayerLampOil", "Set Lantern Oil",
			"Sets the player's lantern oil level directly (0-100).",
			eScriptNodeCat_Player,
			{
				MakeParam("oil", "Oil (0-100)", eScriptParam_Float, "100.0")
			}));

		v.push_back(MakeActionDef("AddPlayerLampOil", "Add Lantern Oil",
			"Adds or subtracts oil from the player's lantern.",
			eScriptNodeCat_Player,
			{
				MakeParam("oil", "Delta Oil", eScriptParam_Float, "25.0")
			}));

		v.push_back(MakeActionDef("SetLanternActive", "Set Lantern On / Off",
			"Turns the player's lantern on or off with optional equip/extinguish effects.",
			eScriptNodeCat_Player,
			{
				MakeParam("active", "Lantern On", eScriptParam_Bool, "true"),
				MakeParam("effects", "Play Effects", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("SetLanternDisabled", "Disable Player Lantern",
			"Prevents or allows the player to turn on their lantern.",
			eScriptNodeCat_Player,
			{
				MakeParam("disabled", "Disable Lantern", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("FadePlayerFOVMulTo", "Fade Player FOV",
			"Smoothly fades the player's camera FOV multiplier (1.0 = normal).",
			eScriptNodeCat_Player,
			{
				MakeParam("mul", "FOV Multiplier", eScriptParam_Float, "0.7"),
				MakeParam("speed", "Fade Speed", eScriptParam_Float, "2.0")
			}));

		v.push_back(MakeActionDef("FadePlayerAspectMulTo", "Fade Player Aspect Ratio",
			"Smoothly warps the player's camera aspect ratio multiplier (1.0 = normal).",
			eScriptNodeCat_Player,
			{
				MakeParam("mul", "Aspect Multiplier", eScriptParam_Float, "1.15"),
				MakeParam("speed", "Fade Speed", eScriptParam_Float, "2.0")
			}));

		v.push_back(MakeActionDef("FadePlayerRollTo", "Fade Player Camera Roll",
			"Tilts the player's camera roll angle in degrees (0.0 = level).",
			eScriptNodeCat_Player,
			{
				MakeParam("angle", "Roll Angle (deg)", eScriptParam_Float, "35.0"),
				MakeParam("speed_mul", "Speed Multiplier", eScriptParam_Float, "5.0"),
				MakeParam("max_speed", "Max Speed", eScriptParam_Float, "15.0")
			}));

		v.push_back(MakeActionDef("MovePlayerHeadPos", "Move Player Head Offset",
			"Offsets the player's head position (e.g. Y = -0.8 to collapse to the floor, 0,0,0 to stand).",
			eScriptNodeCat_Player,
			{
				MakeParam("x", "Offset X", eScriptParam_Float, "0.0"),
				MakeParam("y", "Offset Y", eScriptParam_Float, "-0.8"),
				MakeParam("z", "Offset Z", eScriptParam_Float, "0.0"),
				MakeParam("speed", "Move Speed", eScriptParam_Float, "2.0"),
				MakeParam("slow_dist", "Slowdown Dist", eScriptParam_Float, "0.2")
			}));

		v.push_back(MakeActionDef("SetPlayerMoveSpeedMul", "Set Player Walk Speed Mul",
			"Scales player walking speed (1.0 = normal, 0.5 = half speed).",
			eScriptNodeCat_Player,
			{
				MakeParam("mul", "Speed Multiplier", eScriptParam_Float, "0.6")
			}));

		v.push_back(MakeActionDef("SetPlayerRunSpeedMul", "Set Player Run Speed Mul",
			"Scales player sprinting speed (1.0 = normal, 0.0 = cannot run).",
			eScriptNodeCat_Player,
			{
				MakeParam("mul", "Run Multiplier", eScriptParam_Float, "0.5")
			}));

		v.push_back(MakeActionDef("SetPlayerLookSpeedMul", "Set Player Look Speed Mul",
			"Scales mouse/camera turn sensitivity (1.0 = normal).",
			eScriptNodeCat_Player,
			{
				MakeParam("mul", "Look Multiplier", eScriptParam_Float, "0.5")
			}));

		v.push_back(MakeActionDef("SetPlayerJumpForceMul", "Set Player Jump Force Mul",
			"Scales player jump height (1.0 = normal).",
			eScriptNodeCat_Player,
			{
				MakeParam("mul", "Jump Multiplier", eScriptParam_Float, "1.0")
			}));

		v.push_back(MakeActionDef("SetPlayerJumpDisabled", "Disable Player Jump",
			"Disables or re-enables the player's ability to jump.",
			eScriptNodeCat_Player,
			{
				MakeParam("disabled", "Disable Jump", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("SetPlayerCrouchDisabled", "Disable Player Crouch",
			"Disables or re-enables the player's ability to crouch.",
			eScriptNodeCat_Player,
			{
				MakeParam("disabled", "Disable Crouch", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("SetPlayerFallDamageDisabled", "Disable Fall Damage",
			"Disables or re-enables fall damage for the player.",
			eScriptNodeCat_Player,
			{
				MakeParam("disabled", "Disable Fall Dmg", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("SetPlayerPermaDeathSound", "Set Perma-Death Sound",
			"Sets a custom sound played when the player dies with no checkpoint.",
			eScriptNodeCat_Player,
			{
				MakeParam("sound", "Sound File (.snt)", eScriptParam_String, "player_bodyfall.snt")
			}));

		v.push_back(MakeActionDef("DisableDeathStartSound", "Disable Death Start Sound",
			"Mutes the default sound played at the start of player death.",
			eScriptNodeCat_Player,
			{}));

		v.push_back(MakeActionDef("StartPlayerSpawnPS", "Start Player Spawn Particle",
			"Starts a repeating ambient particle system spawning around the player (e.g. dust/snow .sps).",
			eScriptNodeCat_Player,
			{
				MakeParam("sps_file", "SpawnPS File (.sps)", eScriptParam_String, "dust_particles.sps")
			}));

		v.push_back(MakeActionDef("StopPlayerSpawnPS", "Stop Player Spawn Particle",
			"Stops any active player ambient SpawnPS effect.",
			eScriptNodeCat_Player,
			{}));

		v.push_back(MakeActionDef("ExitInventory", "Force Close Inventory",
			"Immediately closes the player's inventory screen if open.",
			eScriptNodeCat_Player,
			{}));

		v.push_back(MakeActionDef("SetInventoryDisabled", "Disable Player Inventory",
			"Prevents or allows the player to open their inventory.",
			eScriptNodeCat_Player,
			{
				MakeParam("disabled", "Disable Inventory", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("SetInventoryMessage", "Show Inventory Message",
			"Displays a localized .lang message inside the inventory screen.",
			eScriptNodeCat_Player,
			{
				MakeParam("category", "Lang Category", eScriptParam_LangCategory, "Inventory"),
				MakeParam("entry", "Lang Entry", eScriptParam_LangEntry, "Inv_Msg_1"),
				MakeParam("time", "Duration (0=auto)", eScriptParam_Float, "3.0")
			}));

		// ================================================================
		// 2. DOORS, KEYS & ENTITIES
		// ================================================================
		v.push_back(MakeActionDef("UnlockSwingDoor", "Lock / Unlock SwingDoor",
			"Locks or unlocks a SwingDoor with optional visual/sound effects.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("door", "SwingDoor", eScriptParam_MapEntity, "mansion_door_1"),
				MakeParam("locked", "Locked", eScriptParam_Bool, "false"),
				MakeParam("effects", "Play Effects", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("SwingDoorPush", "Slam / Push SwingDoor",
			"Disables auto-close on a SwingDoor, opens it slightly, and applies a push force.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("door", "SwingDoor", eScriptParam_MapEntity, "mansion_door_1"),
				MakeParam("force_x", "Force X", eScriptParam_Float, "0.0"),
				MakeParam("force_y", "Force Y", eScriptParam_Float, "0.0"),
				MakeParam("force_z", "Force Z", eScriptParam_Float, "800.0")
			}));

		v.push_back(MakeActionDef("DoorGentleMove", "Slow Open / Close Door",
			"Gently creaks a SwingDoor open or closed using local-space force perpendicular to the door.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("door", "SwingDoor", eScriptParam_MapEntity, "mansion_door_1"),
				MakeParam("mode", "Action", eScriptParam_Enum, "Open", "Open|Open Reverse|Close Gently"),
				MakeParam("force", "Creak Force (80-600)", eScriptParam_Float, "180.0"),
				MakeParam("disable_autoclose", "Keep Open (No AutoClose)", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("SetLevelDoorLocked", "Lock / Unlock LevelDoor",
			"Locks or unlocks a LevelDoor transitioning between maps.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("door", "LevelDoor", eScriptParam_MapEntity, "level_door_1"),
				MakeParam("locked", "Locked", eScriptParam_Bool, "false")
			}));

		v.push_back(MakeActionDef("SetEntityActive", "Set Entity Active",
			"Shows (activates) or hides (deactivates) any entity, area, or enemy.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("entity", "Entity / Area", eScriptParam_MapAny, "entity_1"),
				MakeParam("active", "Active", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("SetLampLit", "Set Lamp Lit",
			"Lights or extinguishes a lamp entity with optional fade effects.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("lamp", "Lamp Entity", eScriptParam_MapEntity, "candlestick_1"),
				MakeParam("lit", "Lit", eScriptParam_Bool, "true"),
				MakeParam("effects", "Fade Effects", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("GiveItemFromFile", "Give Inventory Item",
			"Gives the player an item directly into their inventory from an .ent file.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("name", "Internal Name", eScriptParam_String, "key_reward"),
				MakeParam("file", "Entity File (.ent)", eScriptParam_String, "key_study.ent")
			}));

		v.push_back(MakeActionDef("RemoveItem", "Remove Inventory Item",
			"Removes an item (e.g. a used key) from the player's inventory.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("item", "Item Name", eScriptParam_MapEntity, "key_1")
			}));

		v.push_back(MakeActionDef("SetMoveObjectState", "Move Object / Secret Door",
			"Slides a MoveObject (like a secret shelf or portcullis) to a state between 0.0 and 1.0.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("entity", "MoveObject", eScriptParam_MapEntity, "shelf_secret_door_1"),
				MakeParam("state", "Target State (0-1)", eScriptParam_Float, "1.0")
			}));

		v.push_back(MakeActionDef("AddPropForce", "Add Prop Force",
			"Applies a continuous physics force (X, Y, Z) to a prop or door.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("entity", "Prop Entity", eScriptParam_MapEntity, "chair_1"),
				MakeParam("x", "Force X", eScriptParam_Float, "0.0"),
				MakeParam("y", "Force Y", eScriptParam_Float, "0.0"),
				MakeParam("z", "Force Z", eScriptParam_Float, "500.0"),
				MakeParam("coord", "Space", eScriptParam_Enum, "world", "world|local")
			}));

		v.push_back(MakeActionDef("AddPropImpulse", "Add Prop Impulse",
			"Applies an instant physics impulse (X, Y, Z) to a prop.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("entity", "Prop Entity", eScriptParam_MapEntity, "chair_1"),
				MakeParam("x", "Impulse X", eScriptParam_Float, "0.0"),
				MakeParam("y", "Impulse Y", eScriptParam_Float, "2.0"),
				MakeParam("z", "Impulse Z", eScriptParam_Float, "4.0"),
				MakeParam("coord", "Space", eScriptParam_Enum, "world", "world|local")
			}));

		v.push_back(MakeActionDef("SetPropHealth", "Set Prop Health / Break",
			"Sets a breakable prop's health (0 breaks it immediately).",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("entity", "Prop Entity", eScriptParam_MapEntity, "wooden_boards_1"),
				MakeParam("health", "Health (0 = Break)", eScriptParam_Float, "0.0")
			}));

		v.push_back(MakeActionDef("SetPlayerActive", "Freeze / Unfreeze Player",
			"Enables or disables player movement and input (great for cutscenes).",
			eScriptNodeCat_Player,
			{
				MakeParam("active", "Player Active", eScriptParam_Bool, "false")
			}));

		v.push_back(MakeActionDef("ChangeMap", "Change Map",
			"Loads another .map file and spawns the player at the chosen PlayerStartArea.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("map_file", "Map Filename (.map)", eScriptParam_String, "next_level.map"),
				MakeParam("start_pos", "PlayerStartArea", eScriptParam_String, "PlayerStartArea_1"),
				MakeParam("start_sound", "Start Sound", eScriptParam_String, ""),
				MakeParam("end_sound", "End Sound", eScriptParam_String, "")
			}));

		// Additional Doors, Entities, Props, Physics, Levers, Wheels, StickyAreas & Ropes
		v.push_back(MakeActionDef("SetEntityVisible", "Set Entity Visible",
			"Shows or hides an entity visually while keeping its physics active.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("entity", "Entity", eScriptParam_MapEntity, "entity_1"),
				MakeParam("visible", "Visible", eScriptParam_Bool, "false")
			}));

		v.push_back(MakeActionDef("SetEntityPos", "Set Entity Position (XYZ)",
			"Moves an entity directly to exact world XYZ coordinates.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("entity", "Entity", eScriptParam_MapEntity, "entity_1"),
				MakeParam("x", "Pos X", eScriptParam_Float, "0.0"),
				MakeParam("y", "Pos Y", eScriptParam_Float, "0.0"),
				MakeParam("z", "Pos Z", eScriptParam_Float, "0.0")
			}));

		v.push_back(MakeActionDef("SetEntityInteractionDisabled", "Disable Entity Interaction",
			"Disables or re-enables player interaction with an entity.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("entity", "Entity", eScriptParam_MapAny, "entity_1"),
				MakeParam("disabled", "Disable Interaction", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("SetEntityCustomFocusCrossHair", "Set Entity Focus Crosshair",
			"Sets the crosshair icon shown when the player looks at an entity or area.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("entity", "Entity / Area", eScriptParam_MapAny, "ScriptArea_1"),
				MakeParam("crosshair", "Crosshair", eScriptParam_Enum, "Grab", "Default|Grab|Push|Ignite|Pick|LevelDoor|Ladder")
			}));

		v.push_back(MakeActionDef("CreateEntityAtArea", "Spawn Entity at Area",
			"Dynamically creates an .ent entity at the position of a ScriptArea.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("name", "New Entity Name", eScriptParam_String, "spawned_entity_1"),
				MakeParam("file", "Entity File (.ent)", eScriptParam_String, "wood_box01.ent"),
				MakeParam("area", "Target Area", eScriptParam_MapArea, "ScriptArea_1"),
				MakeParam("full_save", "Full Game Save", eScriptParam_Bool, "false")
			}));

		v.push_back(MakeActionDef("ReplaceEntity", "Replace Entity With Another",
			"Replaces an existing entity at its body transform with a new .ent entity.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("entity", "Old Entity", eScriptParam_MapEntity, "entity_1"),
				MakeParam("body", "Body Name (opt.)", eScriptParam_String, ""),
				MakeParam("new_name", "New Entity Name", eScriptParam_String, "new_entity_1"),
				MakeParam("new_file", "New .ent File", eScriptParam_String, "wood_box01.ent"),
				MakeParam("full_save", "Full Game Save", eScriptParam_Bool, "false")
			}));

		v.push_back(MakeActionDef("PlaceEntityAtEntity", "Teleport / Place Entity at Entity",
			"Moves an entity to the position (and optional rotation) of another entity or area.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("entity", "Entity to Move", eScriptParam_MapEntity, "entity_1"),
				MakeParam("target", "Target Entity / Area", eScriptParam_MapAny, "ScriptArea_1"),
				MakeParam("target_body", "Target Body (opt.)", eScriptParam_String, ""),
				MakeParam("use_rot", "Match Rotation", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("GiveItem", "Give Custom Inventory Item",
			"Gives a custom item with explicit Type, SubType, Image, and Amount (GiveItem).",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("name", "Internal Name", eScriptParam_String, "item_1"),
				MakeParam("type", "Item Type", eScriptParam_Enum, "Puzzle", "Puzzle|Lantern|Tinderbox|LampOil|Health|Sanity|Coins"),
				MakeParam("sub_type", "SubType (.lang)", eScriptParam_String, "MyItem"),
				MakeParam("image", "Icon (.tga)", eScriptParam_String, "item_icon.tga"),
				MakeParam("amount", "Amount", eScriptParam_Float, "1.0")
			}));

		v.push_back(MakeActionDef("SetSwingDoorClosed", "Set SwingDoor Closed / Open",
			"Instantly snaps a SwingDoor closed or open with optional effects.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("door", "SwingDoor", eScriptParam_MapEntity, "mansion_door_1"),
				MakeParam("closed", "Closed", eScriptParam_Bool, "true"),
				MakeParam("effects", "Play Effects", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("SetSwingDoorDisableAutoClose", "SwingDoor Disable AutoClose",
			"Prevents or allows a SwingDoor to automatically swing shut when near closed.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("door", "SwingDoor", eScriptParam_MapEntity, "mansion_door_1"),
				MakeParam("disable", "Disable AutoClose", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("SetLevelDoorLockedSound", "Set LevelDoor Locked Sound",
			"Overrides the sound played when the player tries a locked LevelDoor.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("door", "LevelDoor", eScriptParam_MapEntity, "level_door_1"),
				MakeParam("sound", "Sound File (.snt)", eScriptParam_String, "door_level_wood_locked.snt")
			}));

		v.push_back(MakeActionDef("SetLevelDoorLockedText", "Set LevelDoor Locked Text",
			"Sets the .lang message shown when the player tries a locked LevelDoor.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("door", "LevelDoor", eScriptParam_MapEntity, "level_door_1"),
				MakeParam("category", "Lang Category", eScriptParam_LangCategory, "Messages"),
				MakeParam("entry", "Lang Entry", eScriptParam_LangEntry, "DoorLocked")
			}));

		v.push_back(MakeActionDef("SetPropActiveAndFade", "Fade Prop Active / Inactive",
			"Smoothly fades a prop in or out over time (SetPropActiveAndFade).",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("prop", "Prop Entity", eScriptParam_MapEntity, "prop_1"),
				MakeParam("active", "Active", eScriptParam_Bool, "true"),
				MakeParam("time", "Fade Time (sec)", eScriptParam_Float, "1.5")
			}));

		v.push_back(MakeActionDef("SetPropEffectActive", "Set Prop Effect Active",
			"Enables or disables a prop's attached lights, particles, and sounds.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("prop", "Prop Entity", eScriptParam_MapEntity, "prop_1"),
				MakeParam("active", "Effect Active", eScriptParam_Bool, "true"),
				MakeParam("fade_snd", "Fade & Play Sounds", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("SetPropStaticPhysics", "Set Prop Static Physics",
			"Freezes a prop in place (static) or restores dynamic physics.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("prop", "Prop Entity", eScriptParam_MapEntity, "prop_1"),
				MakeParam("static", "Static Physics", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("RotatePropToSpeed", "Rotate Prop to Speed",
			"Continuously spins a prop around an axis (great for fans, gears, valves).",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("prop", "Prop Entity", eScriptParam_MapEntity, "gear_1"),
				MakeParam("acc", "Acceleration", eScriptParam_Float, "2.0"),
				MakeParam("goal_speed", "Goal Speed", eScriptParam_Float, "3.0"),
				MakeParam("ax", "Axis X", eScriptParam_Float, "0.0"),
				MakeParam("ay", "Axis Y", eScriptParam_Float, "1.0"),
				MakeParam("az", "Axis Z", eScriptParam_Float, "0.0"),
				MakeParam("reset_spd", "Reset Speed", eScriptParam_Bool, "false"),
				MakeParam("offset_area", "Pivot Area (opt.)", eScriptParam_MapArea, "")
			}));

		v.push_back(MakeActionDef("StopPropMovement", "Stop Prop Movement",
			"Immediately stops any RotatePropToSpeed or scripted movement on a prop.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("prop", "Prop Entity", eScriptParam_MapEntity, "gear_1")
			}));

		v.push_back(MakeActionDef("AddPropHealth", "Add Prop Health",
			"Adds or subtracts health on a breakable prop.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("prop", "Prop Entity", eScriptParam_MapEntity, "wooden_boards_1"),
				MakeParam("health", "Delta Health", eScriptParam_Float, "-50.0")
			}));

		v.push_back(MakeActionDef("ResetProp", "Reset Prop to Start",
			"Resets a prop back to its original map position, rotation, and state.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("prop", "Prop Entity", eScriptParam_MapEntity, "prop_1")
			}));

		v.push_back(MakeActionDef("PlayPropAnimation", "Play Prop Animation",
			"Plays a named mesh animation on an animated prop entity.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("prop", "Prop Entity", eScriptParam_MapEntity, "prop_1"),
				MakeParam("anim", "Animation Name", eScriptParam_String, "Idle"),
				MakeParam("fade", "Fade Time (sec)", eScriptParam_Float, "0.25"),
				MakeParam("loop", "Loop", eScriptParam_Bool, "false"),
				MakeParam("callback", "Callback (opt.)", eScriptParam_String, "")
			}));

		v.push_back(MakeActionDef("SetMoveObjectStateExt", "Move Object (Extended Speed)",
			"Moves a MoveObject to target state with custom acceleration, max speed, and slowdown.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("entity", "MoveObject", eScriptParam_MapEntity, "shelf_secret_door_1"),
				MakeParam("state", "Target State (0-1)", eScriptParam_Float, "1.0"),
				MakeParam("acc", "Acceleration", eScriptParam_Float, "2.0"),
				MakeParam("max_spd", "Max Speed", eScriptParam_Float, "2.0"),
				MakeParam("slow_dist", "Slowdown Dist", eScriptParam_Float, "0.2"),
				MakeParam("reset_spd", "Reset Speed", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("AddBodyForce", "Add Body Force",
			"Applies a continuous physics force directly to a named physics body.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("body", "Body Name", eScriptParam_MapEntity, "entity_1_Body_1"),
				MakeParam("x", "Force X", eScriptParam_Float, "0.0"),
				MakeParam("y", "Force Y", eScriptParam_Float, "0.0"),
				MakeParam("z", "Force Z", eScriptParam_Float, "500.0"),
				MakeParam("coord", "Space", eScriptParam_Enum, "world", "world|local")
			}));

		v.push_back(MakeActionDef("AddBodyImpulse", "Add Body Impulse",
			"Applies an instant physics impulse directly to a named physics body.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("body", "Body Name", eScriptParam_MapEntity, "entity_1_Body_1"),
				MakeParam("x", "Impulse X", eScriptParam_Float, "0.0"),
				MakeParam("y", "Impulse Y", eScriptParam_Float, "2.0"),
				MakeParam("z", "Impulse Z", eScriptParam_Float, "4.0"),
				MakeParam("coord", "Space", eScriptParam_Enum, "world", "world|local")
			}));

		v.push_back(MakeActionDef("BreakJoint", "Break Joint",
			"Breaks a named physics joint immediately (BreakJoint).",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("joint", "Joint Name", eScriptParam_String, "JointHinge_1")
			}));

		v.push_back(MakeActionDef("SetBodyMass", "Set Body Mass",
			"Changes the physics mass of a named body (0 = static).",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("body", "Body Name", eScriptParam_MapEntity, "entity_1_Body_1"),
				MakeParam("mass", "Mass (0=static)", eScriptParam_Float, "5.0")
			}));

		v.push_back(MakeActionDef("AttachPropToProp", "Attach Prop to Prop",
			"Attaches an .ent prop onto a parent prop with local position and rotation offset.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("prop", "Parent Prop", eScriptParam_MapEntity, "prop_1"),
				MakeParam("attach_name", "Attached Name", eScriptParam_String, "attached_1"),
				MakeParam("attach_file", "Attached .ent", eScriptParam_String, "torch_static01.ent"),
				MakeParam("px", "Pos X", eScriptParam_Float, "0.0"),
				MakeParam("py", "Pos Y", eScriptParam_Float, "0.0"),
				MakeParam("pz", "Pos Z", eScriptParam_Float, "0.0"),
				MakeParam("rx", "Rot X", eScriptParam_Float, "0.0"),
				MakeParam("ry", "Rot Y", eScriptParam_Float, "0.0"),
				MakeParam("rz", "Rot Z", eScriptParam_Float, "0.0")
			}));

		v.push_back(MakeActionDef("AddAttachedPropToProp", "Add Attached Prop (Multi)",
			"Adds an additional attached prop onto a parent prop without replacing previous attachments.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("prop", "Parent Prop", eScriptParam_MapEntity, "prop_1"),
				MakeParam("attach_name", "Attached Name", eScriptParam_String, "attached_1"),
				MakeParam("attach_file", "Attached .ent", eScriptParam_String, "torch_static01.ent"),
				MakeParam("px", "Pos X", eScriptParam_Float, "0.0"),
				MakeParam("py", "Pos Y", eScriptParam_Float, "0.0"),
				MakeParam("pz", "Pos Z", eScriptParam_Float, "0.0"),
				MakeParam("rx", "Rot X", eScriptParam_Float, "0.0"),
				MakeParam("ry", "Rot Y", eScriptParam_Float, "0.0"),
				MakeParam("rz", "Rot Z", eScriptParam_Float, "0.0")
			}));

		v.push_back(MakeActionDef("RemoveAttachedPropFromProp", "Remove Attached Prop",
			"Detaches and removes a previously attached prop from its parent.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("prop", "Parent Prop", eScriptParam_MapEntity, "prop_1"),
				MakeParam("attach_name", "Attached Name", eScriptParam_String, "attached_1")
			}));

		v.push_back(MakeActionDef("SetPropObjectStuckState", "Set Prop Stuck State",
			"Sticks a hinged/sliding prop at min (-1), free (0), or max (+1).",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("prop", "Prop Entity", eScriptParam_MapEntity, "prop_1"),
				MakeParam("state", "Stuck State", eScriptParam_Enum, "0", "-1 (Min)|0 (Free)|1 (Max)")
			}));

		v.push_back(MakeActionDef("SetWheelAngle", "Set Wheel Angle",
			"Rotates a Wheel entity to a specific angle in degrees.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("wheel", "Wheel Entity", eScriptParam_MapEntity, "valve_1"),
				MakeParam("angle", "Angle (deg)", eScriptParam_Float, "90.0"),
				MakeParam("auto_move", "Auto Move", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("SetWheelStuckState", "Set Wheel Stuck State",
			"Locks a Wheel entity at min (-1), free (0), or max (+1).",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("wheel", "Wheel Entity", eScriptParam_MapEntity, "valve_1"),
				MakeParam("state", "Stuck State", eScriptParam_Enum, "0", "-1 (Min)|0 (Free)|1 (Max)"),
				MakeParam("effects", "Play Effects", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("SetWheelInteractionDisablesStuck", "Wheel Interact Unsticks",
			"Allows player interaction to release a wheel's stuck state.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("wheel", "Wheel Entity", eScriptParam_MapEntity, "valve_1"),
				MakeParam("enable", "Enable", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("SetLeverStuckState", "Set Lever Stuck State",
			"Locks a Lever entity at min (-1), free (0), or max (+1).",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("lever", "Lever Entity", eScriptParam_MapEntity, "lever_1"),
				MakeParam("state", "Stuck State", eScriptParam_Enum, "1", "-1 (Min)|0 (Free)|1 (Max)"),
				MakeParam("effects", "Play Effects", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("SetLeverInteractionDisablesStuck", "Lever Interact Unsticks",
			"Allows player interaction to release a lever's stuck state.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("lever", "Lever Entity", eScriptParam_MapEntity, "lever_1"),
				MakeParam("enable", "Enable", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("SetMultiSliderStuckState", "Set MultiSlider Stuck State",
			"Locks a MultiSlider entity to a specific state (-1 = free).",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("slider", "MultiSlider", eScriptParam_MapEntity, "multislider_1"),
				MakeParam("state", "Stuck State", eScriptParam_Int, "0"),
				MakeParam("effects", "Play Effects", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("SetButtonSwitchedOn", "Set Button Switched On",
			"Switches a ButtonSimple entity on or off with optional effects.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("button", "Button Entity", eScriptParam_MapEntity, "button_1"),
				MakeParam("on", "Switched On", eScriptParam_Bool, "true"),
				MakeParam("effects", "Play Effects", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("SetAllowStickyAreaAttachment", "Allow StickyArea Attach",
			"Globally enables or disables props attaching to StickyAreas.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("allow", "Allow Attachment", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("AttachPropToStickyArea", "Attach Prop to StickyArea",
			"Programmatically snaps a prop into a StickyArea.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("area", "StickyArea", eScriptParam_MapArea, "StickyArea_1"),
				MakeParam("prop", "Prop Entity", eScriptParam_MapEntity, "prop_1")
			}));

		v.push_back(MakeActionDef("AttachBodyToStickyArea", "Attach Body to StickyArea",
			"Programmatically snaps a physics body into a StickyArea.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("area", "StickyArea", eScriptParam_MapArea, "StickyArea_1"),
				MakeParam("body", "Body Name", eScriptParam_MapEntity, "entity_1_Body_1")
			}));

		v.push_back(MakeActionDef("DetachFromStickyArea", "Detach From StickyArea",
			"Detaches whatever prop or body is currently attached to a StickyArea.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("area", "StickyArea", eScriptParam_MapArea, "StickyArea_1")
			}));

		v.push_back(MakeActionDef("ConnectEntities", "Connect Two Entities",
			"Connects a main entity (e.g. Lever/Button) to drive another entity dynamically.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("name", "Connection Name", eScriptParam_String, "conn_1"),
				MakeParam("main", "Driver Entity", eScriptParam_MapEntity, "lever_1"),
				MakeParam("target", "Driven Entity", eScriptParam_MapEntity, "door_1"),
				MakeParam("invert", "Invert State", eScriptParam_Bool, "false"),
				MakeParam("states", "States Used (0=All)", eScriptParam_Int, "0"),
				MakeParam("callback", "Callback (opt.)", eScriptParam_String, "")
			}));

		v.push_back(MakeActionDef("InteractConnectPropWithMoveObject", "Connect Prop to MoveObject",
			"Links a wheel or lever directly to smoothly drive a MoveObject.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("name", "Connection Name", eScriptParam_String, "conn_move_1"),
				MakeParam("prop", "Wheel / Lever", eScriptParam_MapEntity, "valve_1"),
				MakeParam("move_obj", "MoveObject", eScriptParam_MapEntity, "gate_1"),
				MakeParam("interact_only", "Interact Only", eScriptParam_Bool, "true"),
				MakeParam("invert", "Invert", eScriptParam_Bool, "false"),
				MakeParam("states", "States Used (0=All)", eScriptParam_Int, "0")
			}));

		v.push_back(MakeActionDef("InteractConnectPropWithRope", "Connect Lever/Wheel to Rope",
			"Links a wheel or lever to reel a dynamic rope in and out.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("name", "Connection Name", eScriptParam_String, "conn_rope_1"),
				MakeParam("lever", "Wheel / Lever", eScriptParam_MapEntity, "valve_1"),
				MakeParam("rope", "Rope Name", eScriptParam_MapEntity, "RopeArea_1"),
				MakeParam("interact_only", "Interact Only", eScriptParam_Bool, "true"),
				MakeParam("speed_mul", "Speed Mul", eScriptParam_Float, "1.0"),
				MakeParam("min_spd", "Min Speed", eScriptParam_Float, "0.5"),
				MakeParam("max_spd", "Max Speed", eScriptParam_Float, "3.0"),
				MakeParam("invert", "Invert", eScriptParam_Bool, "false"),
				MakeParam("states", "States Used", eScriptParam_Int, "0")
			}));

		v.push_back(MakeActionDef("RemoveEntityCollideCallback", "Remove Collide Callback",
			"Removes a previously registered AddEntityCollideCallback between two entities.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("parent", "Parent (or Player)", eScriptParam_MapAny, "Player"),
				MakeParam("child", "Child / Area", eScriptParam_MapAny, "ScriptArea_1")
			}));

		v.push_back(MakeActionDef("RemoveUseItemCallback", "Remove Use Item Callback",
			"Removes a named AddUseItemCallback.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("name", "Callback Name", eScriptParam_String, "use_key_1")
			}));

		v.push_back(MakeActionDef("RemoveCombineCallback", "Remove Combine Callback",
			"Removes a named AddCombineCallback.",
			eScriptNodeCat_DoorsEntities,
			{
				MakeParam("name", "Callback Name", eScriptParam_String, "combine_1")
			}));

		// ================================================================
		// 3. AUDIO, LIGHTS & SCARES
		// ================================================================
		v.push_back(MakeActionDef("PlaySoundAtEntity", "Play 3D Sound at Entity",
			"Plays a .snt sound in 3D space at the position of any entity, area, or Player.",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("sound_name", "Sound ID (optional)", eScriptParam_String, ""),
				MakeParam("sound_file", "Sound File (.snt)", eScriptParam_String, "unlock_door.snt"),
				MakeParam("entity", "At Entity / Player", eScriptParam_MapAny, "Player"),
				MakeParam("fade_time", "Fade In (sec)", eScriptParam_Float, "0.0"),
				MakeParam("save_sound", "Save State", eScriptParam_Bool, "false")
			}));

		v.push_back(MakeActionDef("PlayGuiSound", "Play 2D / Scare Sound",
			"Plays a non-directional sound directly in the player's ears.",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("sound_file", "Sound File (.snt)", eScriptParam_String, "react_scare.snt"),
				MakeParam("volume", "Volume (0-1)", eScriptParam_Float, "1.0")
			}));

		v.push_back(MakeActionDef("StopSound", "Stop Named Sound",
			"Fades out and stops a previously named playing sound.",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("sound_name", "Sound ID", eScriptParam_MapSound, "Sound_1"),
				MakeParam("fade_time", "Fade Out (sec)", eScriptParam_Float, "1.0")
			}));

		v.push_back(MakeActionDef("PlayMusic", "Play Music Track",
			"Starts playing an .ogg music track with priority and loop settings.",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("music_file", "Music File (.ogg)", eScriptParam_String, "04_amb.ogg"),
				MakeParam("loop", "Loop", eScriptParam_Bool, "true"),
				MakeParam("volume", "Volume (0-1)", eScriptParam_Float, "0.8"),
				MakeParam("fade_time", "Fade In (sec)", eScriptParam_Float, "2.0"),
				MakeParam("prio", "Priority", eScriptParam_Int, "1"),
				MakeParam("resume", "Resume Track", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("StopMusic", "Stop Music",
			"Fades out music playing at the specified priority level.",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("fade_time", "Fade Out (sec)", eScriptParam_Float, "2.0"),
				MakeParam("prio", "Priority", eScriptParam_Int, "1")
			}));

		v.push_back(MakeActionDef("FadeLightTo", "Fade Light Color & Radius",
			"Smoothly fades a PointLight, SpotLight, or BoxLight to a new RGBA color and radius.",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("light", "Light Name", eScriptParam_MapLight, "PointLight_1"),
				MakeParam("r", "Red (0-1)", eScriptParam_Float, "1.0"),
				MakeParam("g", "Green (0-1)", eScriptParam_Float, "0.6"),
				MakeParam("b", "Blue (0-1)", eScriptParam_Float, "0.3"),
				MakeParam("a", "Alpha (0-1)", eScriptParam_Float, "1.0"),
				MakeParam("radius", "Radius (-1 keep)", eScriptParam_Float, "-1.0"),
				MakeParam("time", "Fade Time (sec)", eScriptParam_Float, "1.5")
			}));

		v.push_back(MakeActionDef("SetLightVisible", "Set Light Visible",
			"Instantly turns a light on or off.",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("light", "Light Name", eScriptParam_MapLight, "PointLight_1"),
				MakeParam("visible", "Visible", eScriptParam_Bool, "false")
			}));

		v.push_back(MakeActionDef("CreateParticleAtEntity", "Spawn Particle System",
			"Spawns a .ps particle effect at an entity or area.",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("ps_name", "Particle ID", eScriptParam_String, "ps_effect_1"),
				MakeParam("ps_file", "Particle File (.ps)", eScriptParam_String, "ps_dust_falling.ps"),
				MakeParam("entity", "At Entity / Area", eScriptParam_MapAny, "ScriptArea_1"),
				MakeParam("save_ps", "Save State", eScriptParam_Bool, "false")
			}));

		v.push_back(MakeActionDef("GiveSanityDamage", "Give Sanity Damage",
			"Reduces player sanity and optionally plays the visual distortion effect.",
			eScriptNodeCat_Player,
			{
				MakeParam("amount", "Damage Amount", eScriptParam_Float, "15.0"),
				MakeParam("use_effect", "Visual Effect", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("GiveSanityBoost", "Give Sanity Boost",
			"Restores sanity to the player (Small or Full boost).",
			eScriptNodeCat_Player,
			{
				MakeParam("size", "Boost Size", eScriptParam_Enum, "Small", "Small|Full")
			}));

		v.push_back(MakeActionDef("StartPlayerLookAt", "Force Player Look At",
			"Smoothly turns the player camera to look at a target entity or area.",
			eScriptNodeCat_Player,
			{
				MakeParam("target", "Look Target", eScriptParam_MapAny, "ScriptArea_Look_1"),
				MakeParam("speed_mul", "Speed Multiplier", eScriptParam_Float, "3.0"),
				MakeParam("max_speed", "Max Speed", eScriptParam_Float, "5.0")
			}));

		v.push_back(MakeActionDef("StopPlayerLookAt", "Stop Player Look At",
			"Releases forced camera look and returns control to the player.",
			eScriptNodeCat_Player,
			{}));

		v.push_back(MakeActionDef("StartScreenShake", "Start Screen Shake",
			"Shakes the player's camera for dramatic impact or scares.",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("amount", "Intensity", eScriptParam_Float, "0.06"),
				MakeParam("time", "Duration (sec)", eScriptParam_Float, "0.8"),
				MakeParam("fade_in", "Fade In (sec)", eScriptParam_Float, "0.1"),
				MakeParam("fade_out", "Fade Out (sec)", eScriptParam_Float, "0.4")
			}));

		v.push_back(MakeActionDef("FadeOutScreen", "Fade Screen to Black",
			"Fades the player's screen smoothly to black.",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("time", "Fade Time (sec)", eScriptParam_Float, "1.5")
			}));

		v.push_back(MakeActionDef("FadeInScreen", "Fade Screen Back In",
			"Fades the screen back in from black.",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("time", "Fade Time (sec)", eScriptParam_Float, "1.5")
			}));

		v.push_back(MakeActionDef("FadeImageTrail", "Fade Image Trail (Blur)",
			"Applies a dizzy/blurred motion trail effect (0.0 disables it).",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("amount", "Amount (0-2)", eScriptParam_Float, "1.2"),
				MakeParam("speed", "Fade Speed", eScriptParam_Float, "1.0")
			}));

		v.push_back(MakeActionDef("ReactScare", "Instant Scare Impulse",
			"Combo action: plays a scare sound, gives sanity damage, and shakes the screen.",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("sound_file", "Scare Sound (.snt)", eScriptParam_String, "react_scare.snt"),
				MakeParam("sanity_dmg", "Sanity Damage", eScriptParam_Float, "15.0"),
				MakeParam("shake_amt", "Shake Amount", eScriptParam_Float, "0.05")
			}));

		// Additional Audio, Particles, Lights, Fog, SkyBox, Voices & Insanity
		v.push_back(MakeActionDef("FadeInSound", "Fade In Map Sound",
			"Fades in a pre-placed map Sound entity over time.",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("sound_name", "Map Sound Name", eScriptParam_MapSound, "Sound_1"),
				MakeParam("fade_time", "Fade In (sec)", eScriptParam_Float, "2.0"),
				MakeParam("play_start", "Play From Start", eScriptParam_Bool, "false")
			}));

		v.push_back(MakeActionDef("FadeGlobalSoundVolume", "Fade Global Sound Volume",
			"Smoothly fades master sound volume across the entire game (1.0 = full).",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("volume", "Target Volume (0-1)", eScriptParam_Float, "0.3"),
				MakeParam("time", "Fade Time (sec)", eScriptParam_Float, "1.5")
			}));

		v.push_back(MakeActionDef("FadeGlobalSoundSpeed", "Fade Global Sound Pitch/Speed",
			"Smoothly shifts global audio playback speed/pitch (1.0 = normal, 0.5 = slow-mo).",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("speed", "Target Speed", eScriptParam_Float, "0.65"),
				MakeParam("time", "Fade Time (sec)", eScriptParam_Float, "1.5")
			}));

		v.push_back(MakeActionDef("PreloadSound", "Preload Sound (.snt)",
			"Preloads a .snt sound in OnStart to prevent first-play stutter.",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("sound_file", "Sound File (.snt)", eScriptParam_String, "react_scare.snt")
			}));

		v.push_back(MakeActionDef("PreloadParticleSystem", "Preload Particle (.ps)",
			"Preloads a .ps particle system in OnStart to prevent first-spawn stutter.",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("ps_file", "Particle File (.ps)", eScriptParam_String, "ps_dust_falling.ps")
			}));

		v.push_back(MakeActionDef("DestroyParticleSystem", "Destroy Particle System",
			"Stops and removes a named spawned particle system.",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("ps_name", "Particle ID", eScriptParam_String, "ps_effect_1")
			}));

		v.push_back(MakeActionDef("CreateParticleSystemAtEntityExt", "Spawn Particle (Extended)",
			"Spawns a .ps particle system with custom RGBA tint and distance fade.",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("ps_name", "Particle ID", eScriptParam_String, "ps_ext_1"),
				MakeParam("ps_file", "Particle File (.ps)", eScriptParam_String, "ps_dust_falling.ps"),
				MakeParam("entity", "At Entity / Area", eScriptParam_MapAny, "ScriptArea_1"),
				MakeParam("save_ps", "Save State", eScriptParam_Bool, "false"),
				MakeParam("r", "Red (0-1)", eScriptParam_Float, "1.0"),
				MakeParam("g", "Green (0-1)", eScriptParam_Float, "1.0"),
				MakeParam("b", "Blue (0-1)", eScriptParam_Float, "1.0"),
				MakeParam("a", "Alpha (0-1)", eScriptParam_Float, "1.0"),
				MakeParam("fade_dist", "Fade At Distance", eScriptParam_Bool, "false"),
				MakeParam("min_end", "Min Fade End", eScriptParam_Float, "1.0"),
				MakeParam("min_start", "Min Fade Start", eScriptParam_Float, "2.0"),
				MakeParam("max_start", "Max Fade Start", eScriptParam_Float, "20.0"),
				MakeParam("max_end", "Max Fade End", eScriptParam_Float, "25.0")
			}));

		v.push_back(MakeActionDef("SetLightFlickerActive", "Set Light Flicker Active",
			"Enables or disables flickering on a PointLight or SpotLight.",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("light", "Light Name", eScriptParam_MapLight, "PointLight_1"),
				MakeParam("active", "Flicker Active", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("FadeSepiaColorTo", "Fade Sepia Color",
			"Fades the flashback/sepia color filter (0.0 = off, 1.0 = full sepia).",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("amount", "Sepia (0-1)", eScriptParam_Float, "0.8"),
				MakeParam("speed", "Fade Speed", eScriptParam_Float, "1.0")
			}));

		v.push_back(MakeActionDef("FadeRadialBlurTo", "Fade Radial Blur",
			"Fades radial blur intensity (0.0 = off, 0.1 = strong).",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("size", "Blur Size (0-0.2)", eScriptParam_Float, "0.08"),
				MakeParam("speed", "Fade Speed", eScriptParam_Float, "1.0")
			}));

		v.push_back(MakeActionDef("SetRadialBlurStartDist", "Set Radial Blur Start Dist",
			"Sets how close to the center radial blur starts (0.0 - 1.0).",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("dist", "Start Dist (0-1)", eScriptParam_Float, "0.3")
			}));

		v.push_back(MakeActionDef("SetInDarknessEffectsActive", "Enable Darkness Effects",
			"Toggles Amnesia's blue night-vision/darkness screen adaptation.",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("active", "Darkness FX Active", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("SetFogActive", "Set Map Fog Active",
			"Turns global map fog on or off.",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("active", "Fog Active", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("SetFogColor", "Set Map Fog Color",
			"Changes the global map fog RGBA color.",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("r", "Red (0-1)", eScriptParam_Float, "0.08"),
				MakeParam("g", "Green (0-1)", eScriptParam_Float, "0.10"),
				MakeParam("b", "Blue (0-1)", eScriptParam_Float, "0.14"),
				MakeParam("a", "Alpha (0-1)", eScriptParam_Float, "1.0")
			}));

		v.push_back(MakeActionDef("SetFogProperties", "Set Map Fog Properties",
			"Sets global fog start distance, end distance, falloff exponent, and culling.",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("start", "Start Dist", eScriptParam_Float, "2.0"),
				MakeParam("end", "End Dist", eScriptParam_Float, "24.0"),
				MakeParam("falloff", "Falloff Exp", eScriptParam_Float, "1.0"),
				MakeParam("culling", "Enable Culling", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("SetSkyBoxActive", "Set SkyBox Active",
			"Enables or disables the map skybox.",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("active", "SkyBox Active", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("SetSkyBoxTexture", "Set SkyBox Texture",
			"Sets the cubemap .dds texture used by the map skybox.",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("tex", "Texture (.dds)", eScriptParam_String, "skybox_night.dds")
			}));

		v.push_back(MakeActionDef("SetSkyBoxColor", "Set SkyBox Color",
			"Tints the map skybox RGBA color.",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("r", "Red (0-1)", eScriptParam_Float, "1.0"),
				MakeParam("g", "Green (0-1)", eScriptParam_Float, "1.0"),
				MakeParam("b", "Blue (0-1)", eScriptParam_Float, "1.0"),
				MakeParam("a", "Alpha (0-1)", eScriptParam_Float, "1.0")
			}));

		v.push_back(MakeActionDef("AddEffectVoice", "Play Voice Line & Subtitle",
			"Queues a spoken .ogg voice line with localized .lang subtitle (AddEffectVoice).",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("voice_file", "Voice (.ogg)", eScriptParam_String, "voice_01.ogg"),
				MakeParam("effect_file", "Effect (.ogg opt.)", eScriptParam_String, ""),
				MakeParam("cat", "Lang Category", eScriptParam_LangCategory, "Voice"),
				MakeParam("entry", "Lang Entry", eScriptParam_LangEntry, "Line_01"),
				MakeParam("use_pos", "3D Positioned", eScriptParam_Bool, "false"),
				MakeParam("pos_ent", "At Entity (opt.)", eScriptParam_MapAny, ""),
				MakeParam("min_dist", "Min Dist", eScriptParam_Float, "0.0"),
				MakeParam("max_dist", "Max Dist", eScriptParam_Float, "20.0")
			}));

		v.push_back(MakeActionDef("StopAllEffectVoices", "Stop All Effect Voices",
			"Fades out and clears all queued AddEffectVoice dialogue lines.",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("fade_out", "Fade Out (sec)", eScriptParam_Float, "0.5")
			}));

		v.push_back(MakeActionDef("StartInsanityEvent", "Start Insanity Event",
			"Triggers a named insanity event from insanity_events.cfg.",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("event_name", "Insanity Event Name", eScriptParam_String, "Bugs_Swarm")
			}));

		v.push_back(MakeActionDef("StartRandomInsanityEvent", "Start Random Insanity Event",
			"Triggers a random enabled insanity event.",
			eScriptNodeCat_AudioAtmosphere,
			{}));

		v.push_back(MakeActionDef("StopCurrentInsanityEvent", "Stop Current Insanity Event",
			"Immediately stops whichever insanity event is currently active.",
			eScriptNodeCat_AudioAtmosphere,
			{}));

		v.push_back(MakeActionDef("SetInsanitySetEnabled", "Enable Insanity Event Set",
			"Enables or disables a named group of insanity events.",
			eScriptNodeCat_AudioAtmosphere,
			{
				MakeParam("set_name", "Set Name", eScriptParam_String, "Ch01"),
				MakeParam("enabled", "Enabled", eScriptParam_Bool, "true")
			}));

		// ================================================================
		// 4. MESSAGES, QUESTS & NOTES (.lang integrated!)
		// ================================================================
		v.push_back(MakeActionDef("SetMessage", "Show Screen Message",
			"Displays a localized text message from your .lang file on screen.",
			eScriptNodeCat_MessagesQuests,
			{
				MakeParam("category", "Lang Category", eScriptParam_LangCategory, "Messages"),
				MakeParam("entry", "Lang Entry", eScriptParam_LangEntry, "Msg_Example"),
				MakeParam("time", "Duration (0=auto)", eScriptParam_Float, "3.0")
			}));

		v.push_back(MakeActionDef("AddQuest", "Add Journal Quest",
			"Adds a new memento/quest entry from the Journal category in your .lang file.",
			eScriptNodeCat_MessagesQuests,
			{
				MakeParam("quest_name", "Quest ID", eScriptParam_String, "Quest_Door"),
				MakeParam("lang_entry", "Lang Entry (Journal)", eScriptParam_LangEntry, "Quest_Door_Text")
			}));

		v.push_back(MakeActionDef("CompleteQuest", "Complete Journal Quest",
			"Marks an active quest as completed and plays the completion cue.",
			eScriptNodeCat_MessagesQuests,
			{
				MakeParam("quest_name", "Quest ID", eScriptParam_String, "Quest_Door"),
				MakeParam("lang_entry", "Lang Entry (Journal)", eScriptParam_LangEntry, "Quest_Door_Text")
			}));

		v.push_back(MakeActionDef("GiveHint", "Show Hint Banner",
			"Shows a hint banner at the top of the screen from your .lang file.",
			eScriptNodeCat_MessagesQuests,
			{
				MakeParam("hint_name", "Hint ID", eScriptParam_String, "Hint_1"),
				MakeParam("category", "Lang Category", eScriptParam_LangCategory, "Hints"),
				MakeParam("entry", "Lang Entry", eScriptParam_LangEntry, "Hint_Example"),
				MakeParam("time", "Duration (sec)", eScriptParam_Float, "6.0")
			}));

		v.push_back(MakeActionDef("SetDeathHint", "Set Death Hint",
			"Sets the message displayed if the player dies.",
			eScriptNodeCat_MessagesQuests,
			{
				MakeParam("category", "Lang Category", eScriptParam_LangCategory, "DeathHints"),
				MakeParam("entry", "Lang Entry", eScriptParam_LangEntry, "Death_Example")
			}));

		v.push_back(MakeActionDef("AddNote", "Unlock Journal Note",
			"Adds a Note directly to the player's journal.",
			eScriptNodeCat_MessagesQuests,
			{
				MakeParam("entry", "Note Base Name", eScriptParam_LangEntry, "MyNote"),
				MakeParam("icon", "Icon (optional)", eScriptParam_String, "")
			}));

		v.push_back(MakeActionDef("AddDiary", "Unlock Journal Diary",
			"Adds a Diary entry directly to the player's journal.",
			eScriptNodeCat_MessagesQuests,
			{
				MakeParam("entry", "Diary Base Name", eScriptParam_LangEntry, "MyDiary"),
				MakeParam("icon", "Icon (optional)", eScriptParam_String, "")
			}));

		v.push_back(MakeActionDef("AddDebugMessage", "Debug Print Message",
			"Prints a debug message on screen (when debug messages are enabled in Amnesia).",
			eScriptNodeCat_MessagesQuests,
			{
				MakeParam("text", "Message Text", eScriptParam_String, "Event triggered!"),
				MakeParam("check_dups", "Ignore Duplicates", eScriptParam_Bool, "false")
			}));

		// Saves, Checkpoints, Load Screens, Credits, Hints & Logs
		v.push_back(MakeActionDef("AutoSave", "AutoSave Game",
			"Triggers an automatic game checkpoint save (AutoSave).",
			eScriptNodeCat_MessagesQuests,
			{}));

		{
			std::vector<tString> vPins;
			vPins.push_back("Next");
			vPins.push_back("On Respawn");
			v.push_back(MakeActionDef("CheckPoint", "Set CheckPoint (w/ Respawn)",
				"Sets a player respawn CheckPoint with Death Hint and optional 'On Respawn' action chain!",
				eScriptNodeCat_MessagesQuests,
				{
					MakeParam("name", "CheckPoint ID", eScriptParam_String, "CP_1"),
					MakeParam("start_pos", "PlayerStartArea", eScriptParam_MapArea, "PlayerStartArea_1"),
					MakeParam("death_cat", "DeathHint Cat", eScriptParam_LangCategory, "DeathHints"),
					MakeParam("death_entry", "DeathHint Entry", eScriptParam_LangEntry, "Death_1")
				},
				vPins));
		}

		v.push_back(MakeActionDef("SetupLoadScreen", "Setup Loading Screen",
			"Configures the text and image shown on the next map transition loading screen.",
			eScriptNodeCat_MessagesQuests,
			{
				MakeParam("cat", "Lang Category", eScriptParam_LangCategory, "LoadingText"),
				MakeParam("entry", "Lang Entry", eScriptParam_LangEntry, "Load_01"),
				MakeParam("rand_num", "Random Variants (0=None)", eScriptParam_Int, "0"),
				MakeParam("image", "BG Image (.jpg/.tga)", eScriptParam_String, "")
			}));

		v.push_back(MakeActionDef("SetMapDisplayNameEntry", "Set Map Display Name",
			"Sets the localized map name shown on save games (Levels category in .lang).",
			eScriptNodeCat_MessagesQuests,
			{
				MakeParam("entry", "Levels Lang Entry", eScriptParam_LangEntry, "Level_01")
			}));

		v.push_back(MakeActionDef("ClearSavedMaps", "Clear Saved Maps",
			"Clears previously cached map states from the save file.",
			eScriptNodeCat_MessagesQuests,
			{}));

		v.push_back(MakeActionDef("CreateDataCache", "Create Data Cache",
			"Keeps current level textures/models cached across the next map load.",
			eScriptNodeCat_MessagesQuests,
			{}));

		v.push_back(MakeActionDef("DestroyDataCache", "Destroy Data Cache",
			"Releases any cached data from CreateDataCache.",
			eScriptNodeCat_MessagesQuests,
			{}));

		v.push_back(MakeActionDef("StartCredits", "Start End Credits",
			"Ends the story and rolls the credits with music and localized .lang text.",
			eScriptNodeCat_MessagesQuests,
			{
				MakeParam("music", "Credits Music (.ogg)", eScriptParam_String, "ending_alexander.ogg"),
				MakeParam("loop", "Loop Music", eScriptParam_Bool, "false"),
				MakeParam("cat", "Lang Category", eScriptParam_LangCategory, "Ending"),
				MakeParam("entry", "Lang Entry", eScriptParam_LangEntry, "MainCredits"),
				MakeParam("end_num", "Ending Number", eScriptParam_Int, "0")
			}));

		v.push_back(MakeActionDef("AddKeyPart", "Add Key Part (Completion)",
			"Adds a completion key part (used for Amnesia endings/achievements).",
			eScriptNodeCat_MessagesQuests,
			{
				MakeParam("part", "Key Part ID", eScriptParam_Int, "1")
			}));

		v.push_back(MakeActionDef("StartDemoEnd", "Start Demo End Screen",
			"Triggers Amnesia's demo ending screen.",
			eScriptNodeCat_MessagesQuests,
			{}));

		v.push_back(MakeActionDef("UnlockAchievement", "Unlock Achievement",
			"Unlocks a named Steam/game achievement.",
			eScriptNodeCat_MessagesQuests,
			{
				MakeParam("name", "Achievement Name", eScriptParam_String, "Alchemist")
			}));

		v.push_back(MakeActionDef("ReturnOpenJournal", "Return / Open Journal",
			"Controls whether picking up a diary automatically opens the Journal.",
			eScriptNodeCat_MessagesQuests,
			{
				MakeParam("open", "Open Journal", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("SetNumberOfQuestsInMap", "Set Quests Count in Map",
			"Sets the total number of quests in this map for completion tracking.",
			eScriptNodeCat_MessagesQuests,
			{
				MakeParam("count", "Quest Count", eScriptParam_Int, "1")
			}));

		v.push_back(MakeActionDef("RemoveHint", "Remove Hint",
			"Removes a previously added hint from the hint system.",
			eScriptNodeCat_MessagesQuests,
			{
				MakeParam("name", "Hint ID", eScriptParam_String, "Hint_1")
			}));

		v.push_back(MakeActionDef("BlockHint", "Block Hint",
			"Prevents a specific hint ID from ever showing.",
			eScriptNodeCat_MessagesQuests,
			{
				MakeParam("name", "Hint ID", eScriptParam_String, "SanityHit")
			}));

		v.push_back(MakeActionDef("UnBlockHint", "Unblock Hint",
			"Re-enables a previously blocked hint ID.",
			eScriptNodeCat_MessagesQuests,
			{
				MakeParam("name", "Hint ID", eScriptParam_String, "SanityHit")
			}));

		v.push_back(MakeActionDef("Print", "Print to hpl.log",
			"Writes a string directly to hpl.log.",
			eScriptNodeCat_MessagesQuests,
			{
				MakeParam("text", "Log Text", eScriptParam_String, "Debug log line")
			}));

		v.push_back(MakeActionDef("ProgLog", "ProgLog Message",
			"Writes a categorized message to the progress log (Low, Medium, High).",
			eScriptNodeCat_MessagesQuests,
			{
				MakeParam("level", "Level", eScriptParam_Enum, "Medium", "Low|Medium|High"),
				MakeParam("msg", "Message", eScriptParam_String, "Milestone reached")
			}));

		// ================================================================
		// 5. FLOW, TIMERS & LOGIC
		// ================================================================
		v.push_back(MakeActionDef("StartEventSequence", "Start Event Sequence",
			"Runs a cutscene, flashback, or scare timeline built in the Event Creator (calls StartEvent_<Name>()).",
			eScriptNodeCat_FlowLogic,
			{
				MakeParam("event_name", "Event Sequence", eScriptParam_EventSequence, "NewEvent")
			}));

		{
			std::vector<tString> vPins;
			vPins.push_back("After Delay");
			v.push_back(MakeActionDef("Delay", "Delay (Auto-Timer)",
				"Waits N seconds, then runs everything connected to 'After Delay' via an auto-generated AddTimer callback!",
				eScriptNodeCat_FlowLogic,
				{
					MakeParam("seconds", "Wait Seconds", eScriptParam_Float, "1.5")
				},
				vPins));
		}

		{
			std::vector<tString> vPins;
			vPins.push_back("Then 1");
			vPins.push_back("Then 2");
			vPins.push_back("Then 3");
			v.push_back(MakeActionDef("Sequence", "Sequence (3 Branches)",
				"Runs Branch 1, then Branch 2, then Branch 3 in order.",
				eScriptNodeCat_FlowLogic,
				{},
				vPins));
		}

		v.push_back(MakeActionDef("SetLocalVarInt", "Set Local Variable (Int)",
			"Stores an integer value in a map-local variable.",
			eScriptNodeCat_FlowLogic,
			{
				MakeParam("var_name", "Variable Name", eScriptParam_String, "MyCounter"),
				MakeParam("value", "Value", eScriptParam_Int, "1")
			}));

		v.push_back(MakeActionDef("AddLocalVarInt", "Add to Local Variable",
			"Adds (or subtracts) an integer amount to a map-local variable.",
			eScriptNodeCat_FlowLogic,
			{
				MakeParam("var_name", "Variable Name", eScriptParam_String, "MyCounter"),
				MakeParam("amount", "Add Amount", eScriptParam_Int, "1")
			}));

		{
			std::vector<tString> vPins;
			vPins.push_back("True");
			vPins.push_back("False");
			v.push_back(MakeActionDef("IfLocalVarInt", "If Local Variable",
				"Checks a map-local integer variable and runs either the True or False branch.",
				eScriptNodeCat_FlowLogic,
				{
					MakeParam("var_name", "Variable Name", eScriptParam_String, "MyCounter"),
					MakeParam("op", "Operator", eScriptParam_Enum, "==", "==|!=|<|>|<=|>="),
					MakeParam("value", "Compare Value", eScriptParam_Int, "1")
				},
				vPins));
		}

		{
			std::vector<tString> vPins;
			vPins.push_back("Branch A");
			vPins.push_back("Branch B");
			v.push_back(MakeActionDef("RandomBranch", "50/50 Random Branch",
				"Randomly picks either Branch A or Branch B each time it runs.",
				eScriptNodeCat_FlowLogic,
				{},
				vPins));
		}

		v.push_back(MakeActionDef("StartTimer", "Start Custom Timer",
			"Starts an AddTimer call targeting an 'On Custom Timer' node by callback name.",
			eScriptNodeCat_FlowLogic,
			{
				MakeParam("timer_name", "Timer Name", eScriptParam_String, "timer_1"),
				MakeParam("seconds", "Seconds", eScriptParam_Float, "2.0"),
				MakeParam("func_name", "Callback Name", eScriptParam_String, "OnMyTimer")
			}));

		v.push_back(MakeActionDef("RemoveTimer", "Remove / Stop Timer",
			"Cancels an active AddTimer by name (RemoveTimer).",
			eScriptNodeCat_FlowLogic,
			{
				MakeParam("timer_name", "Timer Name", eScriptParam_String, "timer_1")
			}));

		// Local & Global Variables (Float / String / Int)
		v.push_back(MakeActionDef("SetLocalVarFloat", "Set Local Variable (Float)",
			"Stores a float value in a map-local variable.",
			eScriptNodeCat_FlowLogic,
			{
				MakeParam("var_name", "Variable Name", eScriptParam_String, "MyFloat"),
				MakeParam("value", "Float Value", eScriptParam_Float, "1.0")
			}));

		v.push_back(MakeActionDef("AddLocalVarFloat", "Add to Local Variable (Float)",
			"Adds a float amount to a map-local variable.",
			eScriptNodeCat_FlowLogic,
			{
				MakeParam("var_name", "Variable Name", eScriptParam_String, "MyFloat"),
				MakeParam("amount", "Add Amount", eScriptParam_Float, "0.5")
			}));

		v.push_back(MakeActionDef("SetLocalVarString", "Set Local Variable (String)",
			"Stores a string value in a map-local variable.",
			eScriptNodeCat_FlowLogic,
			{
				MakeParam("var_name", "Variable Name", eScriptParam_String, "MyText"),
				MakeParam("value", "String Value", eScriptParam_String, "ready")
			}));

		v.push_back(MakeActionDef("AddLocalVarString", "Append Local String Var",
			"Appends text to a map-local string variable.",
			eScriptNodeCat_FlowLogic,
			{
				MakeParam("var_name", "Variable Name", eScriptParam_String, "MyText"),
				MakeParam("value", "Append Text", eScriptParam_String, "_done")
			}));

		v.push_back(MakeActionDef("SetGlobalVarInt", "Set Global Variable (Int)",
			"Stores an integer variable that persists across ALL maps!",
			eScriptNodeCat_FlowLogic,
			{
				MakeParam("var_name", "Global Var Name", eScriptParam_String, "StoryStage"),
				MakeParam("value", "Int Value", eScriptParam_Int, "1")
			}));

		v.push_back(MakeActionDef("AddGlobalVarInt", "Add Global Variable (Int)",
			"Adds an integer amount to a cross-map global variable.",
			eScriptNodeCat_FlowLogic,
			{
				MakeParam("var_name", "Global Var Name", eScriptParam_String, "StoryStage"),
				MakeParam("amount", "Add Amount", eScriptParam_Int, "1")
			}));

		v.push_back(MakeActionDef("SetGlobalVarFloat", "Set Global Variable (Float)",
			"Stores a float variable that persists across ALL maps.",
			eScriptNodeCat_FlowLogic,
			{
				MakeParam("var_name", "Global Var Name", eScriptParam_String, "GlobalTimer"),
				MakeParam("value", "Float Value", eScriptParam_Float, "1.0")
			}));

		v.push_back(MakeActionDef("AddGlobalVarFloat", "Add Global Variable (Float)",
			"Adds a float amount to a cross-map global variable.",
			eScriptNodeCat_FlowLogic,
			{
				MakeParam("var_name", "Global Var Name", eScriptParam_String, "GlobalTimer"),
				MakeParam("amount", "Add Amount", eScriptParam_Float, "0.5")
			}));

		v.push_back(MakeActionDef("SetGlobalVarString", "Set Global Variable (String)",
			"Stores a string variable that persists across ALL maps.",
			eScriptNodeCat_FlowLogic,
			{
				MakeParam("var_name", "Global Var Name", eScriptParam_String, "EndingChoice"),
				MakeParam("value", "String Value", eScriptParam_String, "good")
			}));

		v.push_back(MakeActionDef("AddGlobalVarString", "Append Global String Var",
			"Appends text to a cross-map global string variable.",
			eScriptNodeCat_FlowLogic,
			{
				MakeParam("var_name", "Global Var Name", eScriptParam_String, "EndingChoice"),
				MakeParam("value", "Append Text", eScriptParam_String, "_plus")
			}));

		// Full Conditional Branch (True/False) Nodes for ALL HPL2 Engine Queries!
		{
			std::vector<tString> vTF;
			vTF.push_back("True");
			vTF.push_back("False");

			v.push_back(MakeActionDef("IfLocalVarFloat", "If Local Float Var",
				"Branches based on GetLocalVarFloat.",
				eScriptNodeCat_FlowLogic,
				{
					MakeParam("var_name", "Variable Name", eScriptParam_String, "MyFloat"),
					MakeParam("op", "Operator", eScriptParam_Enum, ">=", "==|!=|<|>|<=|>="),
					MakeParam("value", "Compare Value", eScriptParam_Float, "1.0")
				}, vTF));

			v.push_back(MakeActionDef("IfLocalVarString", "If Local String Var",
				"Branches based on GetLocalVarString.",
				eScriptNodeCat_FlowLogic,
				{
					MakeParam("var_name", "Variable Name", eScriptParam_String, "MyText"),
					MakeParam("op", "Operator", eScriptParam_Enum, "==", "==|!="),
					MakeParam("value", "Compare String", eScriptParam_String, "ready")
				}, vTF));

			v.push_back(MakeActionDef("IfGlobalVarInt", "If Global Int Var",
				"Branches based on cross-map GetGlobalVarInt.",
				eScriptNodeCat_FlowLogic,
				{
					MakeParam("var_name", "Global Var Name", eScriptParam_String, "StoryStage"),
					MakeParam("op", "Operator", eScriptParam_Enum, "==", "==|!=|<|>|<=|>="),
					MakeParam("value", "Compare Value", eScriptParam_Int, "1")
				}, vTF));

			v.push_back(MakeActionDef("IfGlobalVarFloat", "If Global Float Var",
				"Branches based on cross-map GetGlobalVarFloat.",
				eScriptNodeCat_FlowLogic,
				{
					MakeParam("var_name", "Global Var Name", eScriptParam_String, "GlobalTimer"),
					MakeParam("op", "Operator", eScriptParam_Enum, ">=", "==|!=|<|>|<=|>="),
					MakeParam("value", "Compare Value", eScriptParam_Float, "1.0")
				}, vTF));

			v.push_back(MakeActionDef("IfGlobalVarString", "If Global String Var",
				"Branches based on cross-map GetGlobalVarString.",
				eScriptNodeCat_FlowLogic,
				{
					MakeParam("var_name", "Global Var Name", eScriptParam_String, "EndingChoice"),
					MakeParam("op", "Operator", eScriptParam_Enum, "==", "==|!="),
					MakeParam("value", "Compare String", eScriptParam_String, "good")
				}, vTF));

			v.push_back(MakeActionDef("IfHasItem", "If Player Has Item",
				"Checks HasItem(name) and branches True or False.",
				eScriptNodeCat_FlowLogic,
				{ MakeParam("item", "Item Name", eScriptParam_MapEntity, "key_1") }, vTF));

			v.push_back(MakeActionDef("IfEntityExists", "If Entity Exists",
				"Checks GetEntityExists(name) and branches True or False.",
				eScriptNodeCat_FlowLogic,
				{ MakeParam("entity", "Entity / Area", eScriptParam_MapAny, "entity_1") }, vTF));

			v.push_back(MakeActionDef("IfEntitiesCollide", "If Entities Collide",
				"Checks GetEntitiesCollide(A, B) right now and branches True or False.",
				eScriptNodeCat_FlowLogic,
				{
					MakeParam("ent_a", "Entity A (or Player)", eScriptParam_MapAny, "Player"),
					MakeParam("ent_b", "Entity / Area B", eScriptParam_MapAny, "ScriptArea_1")
				}, vTF));

			v.push_back(MakeActionDef("IfLanternActive", "If Lantern Is Lit",
				"Checks GetLanternActive() and branches True or False.",
				eScriptNodeCat_FlowLogic, {}, vTF));

			v.push_back(MakeActionDef("IfPlayerHealth", "If Player Health",
				"Compares GetPlayerHealth() against a value.",
				eScriptNodeCat_FlowLogic,
				{
					MakeParam("op", "Operator", eScriptParam_Enum, "<=", "==|!=|<|>|<=|>="),
					MakeParam("value", "Health (0-100)", eScriptParam_Float, "50.0")
				}, vTF));

			v.push_back(MakeActionDef("IfPlayerSanity", "If Player Sanity",
				"Compares GetPlayerSanity() against a value.",
				eScriptNodeCat_FlowLogic,
				{
					MakeParam("op", "Operator", eScriptParam_Enum, "<=", "==|!=|<|>|<=|>="),
					MakeParam("value", "Sanity (0-100)", eScriptParam_Float, "50.0")
				}, vTF));

			v.push_back(MakeActionDef("IfPlayerLampOil", "If Lantern Oil",
				"Compares GetPlayerLampOil() against a value.",
				eScriptNodeCat_FlowLogic,
				{
					MakeParam("op", "Operator", eScriptParam_Enum, "<=", "==|!=|<|>|<=|>="),
					MakeParam("value", "Oil (0-100)", eScriptParam_Float, "25.0")
				}, vTF));

			v.push_back(MakeActionDef("IfSwingDoorLocked", "If SwingDoor Is Locked",
				"Checks GetSwingDoorLocked(door) and branches True or False.",
				eScriptNodeCat_FlowLogic,
				{ MakeParam("door", "SwingDoor", eScriptParam_MapEntity, "mansion_door_1") }, vTF));

			v.push_back(MakeActionDef("IfSwingDoorClosed", "If SwingDoor Is Closed",
				"Checks GetSwingDoorClosed(door) and branches True or False.",
				eScriptNodeCat_FlowLogic,
				{ MakeParam("door", "SwingDoor", eScriptParam_MapEntity, "mansion_door_1") }, vTF));

			v.push_back(MakeActionDef("IfSwingDoorState", "If SwingDoor State",
				"Checks GetSwingDoorState(door) (-1=closed, 0=middle, 1=open).",
				eScriptNodeCat_FlowLogic,
				{
					MakeParam("door", "SwingDoor", eScriptParam_MapEntity, "mansion_door_1"),
					MakeParam("op", "Operator", eScriptParam_Enum, "==", "==|!=|<|>|<=|>="),
					MakeParam("state", "State (-1/0/1)", eScriptParam_Int, "1")
				}, vTF));

			v.push_back(MakeActionDef("IfLeverState", "If Lever State",
				"Checks GetLeverState(lever) (-1=min, 0=middle, 1=max).",
				eScriptNodeCat_FlowLogic,
				{
					MakeParam("lever", "Lever Entity", eScriptParam_MapEntity, "lever_1"),
					MakeParam("op", "Operator", eScriptParam_Enum, "==", "==|!=|<|>|<=|>="),
					MakeParam("state", "State (-1/0/1)", eScriptParam_Int, "1")
				}, vTF));

			v.push_back(MakeActionDef("IfQuestAdded", "If Quest Is Added",
				"Checks QuestIsAdded(name) and branches True or False.",
				eScriptNodeCat_FlowLogic,
				{ MakeParam("quest", "Quest ID", eScriptParam_String, "Quest_Door") }, vTF));

			v.push_back(MakeActionDef("IfQuestCompleted", "If Quest Is Completed",
				"Checks QuestIsCompleted(name) and branches True or False.",
				eScriptNodeCat_FlowLogic,
				{ MakeParam("quest", "Quest ID", eScriptParam_String, "Quest_Door") }, vTF));

			v.push_back(MakeActionDef("IfPropInteracted", "If Prop Interacted With",
				"Checks GetPropIsInteractedWith(prop) right now.",
				eScriptNodeCat_FlowLogic,
				{ MakeParam("prop", "Prop Entity", eScriptParam_MapEntity, "prop_1") }, vTF));

			v.push_back(MakeActionDef("IfPropHealth", "If Prop Health",
				"Compares GetPropHealth(prop) against a threshold.",
				eScriptNodeCat_FlowLogic,
				{
					MakeParam("prop", "Prop Entity", eScriptParam_MapEntity, "wooden_boards_1"),
					MakeParam("op", "Operator", eScriptParam_Enum, "<=", "==|!=|<|>|<=|>="),
					MakeParam("health", "Health", eScriptParam_Float, "50.0")
				}, vTF));

			v.push_back(MakeActionDef("IfEffectVoiceActive", "If Effect Voice Playing",
				"Checks GetEffectVoiceActive() right now.",
				eScriptNodeCat_FlowLogic, {}, vTF));

			v.push_back(MakeActionDef("IfFlashbackActive", "If Flashback Is Active",
				"Checks GetFlashbackIsActive() right now.",
				eScriptNodeCat_FlowLogic, {}, vTF));

			v.push_back(MakeActionDef("IfEnemyState", "If Enemy State Equals",
				"Checks GetEnemyStateName(enemy) against Idle, Patrol, Investigate, Alert, Hunt, Search, etc.",
				eScriptNodeCat_FlowLogic,
				{
					MakeParam("enemy", "Enemy Entity", eScriptParam_MapEntity, "servant_grunt_1"),
					MakeParam("state", "State Name", eScriptParam_Enum, "Hunt", "Idle|Patrol|Investigate|Alert|Hunt|Search|Wait|AttackMeleeShort|AttackMeleeLong|AttackRange")
				}, vTF));

			v.push_back(MakeActionDef("IfScriptDebugOn", "If Script Debug Mode On",
				"Checks ScriptDebugOn() (true when running in Amnesia Dev Mode).",
				eScriptNodeCat_FlowLogic, {}, vTF));
		}

		v.push_back(MakeActionDef("CustomCode", "Custom AngelScript Code",
			"Injects any raw AngelScript line directly into the generated chain.",
			eScriptNodeCat_FlowLogic,
			{
				MakeParam("code", "AngelScript Line", eScriptParam_Code, "// Custom code here")
			}));

		{
			std::vector<tString> vPins;
			vPins.push_back("Out");
			v.push_back(MakeActionDef("Reroute", "Reroute Dot",
				"Compact wire junction dot to keep complex node graphs clean and organized.",
				eScriptNodeCat_FlowLogic,
				{},
				vPins));
		}

		{
			cScriptNodeDef d;
			d.msTypeId = "StickyNote";
			d.msTitle = "Sticky Note";
			d.msDescription = "Visual comment card placed directly on the canvas (emits no AngelScript code).";
			d.mCategory = eScriptNodeCat_FlowLogic;
			d.mbIsEvent = true; // No input pin, no output pins
			d.mvParams.push_back(MakeParam("title", "Note Title", eScriptParam_String, "Note"));
			d.mvParams.push_back(MakeParam("text", "Note Text", eScriptParam_String, "Write reminders or TODOs for this script here."));
			d.mvParams.push_back(MakeParam("color", "Card Color", eScriptParam_Enum, "Yellow", "Yellow|Blue|Green|Rose|Violet"));
			v.push_back(d);
		}

		// ================================================================
		// 6. ENEMIES & AI
		// ================================================================
		v.push_back(MakeActionDef("ActivateEnemy", "Spawn / Activate Enemy",
			"Activates an enemy (Grunt, Brute, etc.) placed in the map.",
			eScriptNodeCat_Enemies,
			{
				MakeParam("enemy", "Enemy Entity", eScriptParam_MapEntity, "servant_grunt_1"),
				MakeParam("active", "Active", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("FadeEnemyToSmoke", "Fade Enemy to Smoke",
			"Dissolves an enemy away into smoke with optional sound.",
			eScriptNodeCat_Enemies,
			{
				MakeParam("enemy", "Enemy Entity", eScriptParam_MapEntity, "servant_grunt_1"),
				MakeParam("play_sound", "Play Sound", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("AddEnemyPatrolNode", "Add Enemy Patrol Node",
			"Adds a PathNode waypoint to an enemy's patrol route.",
			eScriptNodeCat_Enemies,
			{
				MakeParam("enemy", "Enemy Entity", eScriptParam_MapEntity, "servant_grunt_1"),
				MakeParam("pathnode", "PathNode", eScriptParam_MapPathNode, "PathNodeArea_1"),
				MakeParam("wait_time", "Wait Time (sec)", eScriptParam_Float, "0.0"),
				MakeParam("anim", "Idle Anim (opt.)", eScriptParam_String, "")
			}));

		v.push_back(MakeActionDef("ClearEnemyPatrolNodes", "Clear Enemy Patrol",
			"Clears all queued patrol PathNodes from an enemy.",
			eScriptNodeCat_Enemies,
			{
				MakeParam("enemy", "Enemy Entity", eScriptParam_MapEntity, "servant_grunt_1")
			}));

		v.push_back(MakeActionDef("ShowEnemyPlayerPosition", "Hunt Player Immediately",
			"Reveals the player's exact position to an enemy so it immediately hunts them.",
			eScriptNodeCat_Enemies,
			{
				MakeParam("enemy", "Enemy Entity", eScriptParam_MapEntity, "servant_grunt_1")
			}));

		v.push_back(MakeActionDef("AlertEnemyOfPlayerPresence", "Alert Enemy (Investigate)",
			"Alerts an enemy to investigate the player's general area.",
			eScriptNodeCat_Enemies,
			{
				MakeParam("enemy", "Enemy Entity", eScriptParam_MapEntity, "servant_grunt_1")
			}));

		v.push_back(MakeActionDef("SetEnemyDisableTriggers", "Disable Enemy Triggers",
			"Prevents an enemy from noticing the player (great for scripted walk-bys).",
			eScriptNodeCat_Enemies,
			{
				MakeParam("enemy", "Enemy Entity", eScriptParam_MapEntity, "servant_grunt_1"),
				MakeParam("disable", "Disable Triggers", eScriptParam_Bool, "true")
			}));

		// Additional Enemies, NPCs & AMFP Pig Actions
		v.push_back(MakeActionDef("SetEnemyDisabled", "Disable / Freeze Enemy AI",
			"Completely disables or re-enables an enemy's AI updates.",
			eScriptNodeCat_Enemies,
			{
				MakeParam("enemy", "Enemy Entity", eScriptParam_MapEntity, "servant_grunt_1"),
				MakeParam("disabled", "Disabled", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("SetEnemyIsHallucination", "Set Enemy Hallucination",
			"Makes an enemy vanish into smoke upon reaching the player.",
			eScriptNodeCat_Enemies,
			{
				MakeParam("enemy", "Enemy Entity", eScriptParam_MapEntity, "servant_grunt_1"),
				MakeParam("hallucination", "Is Hallucination", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("SetEnemySanityDecreaseActive", "Set Enemy Sanity Drain",
			"Enables or disables sanity drain when the player sees this enemy.",
			eScriptNodeCat_Enemies,
			{
				MakeParam("enemy", "Enemy Entity", eScriptParam_MapEntity, "servant_grunt_1"),
				MakeParam("active", "Sanity Drain Active", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("TeleportEnemyToNode", "Teleport Enemy to PathNode",
			"Instantly teleports an enemy to a PathNodeArea.",
			eScriptNodeCat_Enemies,
			{
				MakeParam("enemy", "Enemy Entity", eScriptParam_MapEntity, "servant_grunt_1"),
				MakeParam("node", "PathNode", eScriptParam_MapPathNode, "PathNodeArea_1"),
				MakeParam("change_y", "Snap Y Height", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("TeleportEnemyToEntity", "Teleport Enemy to Entity",
			"Instantly teleports an enemy to any entity or area.",
			eScriptNodeCat_Enemies,
			{
				MakeParam("enemy", "Enemy Entity", eScriptParam_MapEntity, "servant_grunt_1"),
				MakeParam("target", "Target Entity / Area", eScriptParam_MapAny, "ScriptArea_1"),
				MakeParam("body", "Target Body (opt.)", eScriptParam_String, ""),
				MakeParam("change_y", "Snap Y Height", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("SetNPCAwake", "Set NPC Awake",
			"Wakes up or puts an NPC character to sleep.",
			eScriptNodeCat_Enemies,
			{
				MakeParam("npc", "NPC Entity", eScriptParam_MapEntity, "agrippa_1"),
				MakeParam("awake", "Awake", eScriptParam_Bool, "true"),
				MakeParam("effects", "Play Effects", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("SetNPCFollowPlayer", "Set NPC Look/Follow Player",
			"Makes an NPC's head track the player.",
			eScriptNodeCat_Enemies,
			{
				MakeParam("npc", "NPC Entity", eScriptParam_MapEntity, "agrippa_1"),
				MakeParam("follow", "Follow Player", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("ChangeManPigPose", "Change ManPig Pose [AMFP]",
			"Switches an AMFP ManPig between Biped and Quadruped pose.",
			eScriptNodeCat_Enemies,
			{
				MakeParam("enemy", "ManPig Entity", eScriptParam_MapEntity, "manpig_1"),
				MakeParam("pose", "Pose Type", eScriptParam_Enum, "Biped", "Biped|Quadruped")
			}));

		v.push_back(MakeActionDef("SetTeslaPigFadeDisabled", "TeslaPig Disable Fade [AMFP]",
			"Disables an AMFP TeslaPig's flickering visibility fade.",
			eScriptNodeCat_Enemies,
			{
				MakeParam("enemy", "TeslaPig Entity", eScriptParam_MapEntity, "tesla_1"),
				MakeParam("disabled", "Disable Fade", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("SetTeslaPigSoundDisabled", "TeslaPig Disable Sound [AMFP]",
			"Disables an AMFP TeslaPig's electric sound effects.",
			eScriptNodeCat_Enemies,
			{
				MakeParam("enemy", "TeslaPig Entity", eScriptParam_MapEntity, "tesla_1"),
				MakeParam("disabled", "Disable Sound", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("SetTeslaPigEasyEscapeDisabled", "TeslaPig Disable Easy Escape [AMFP]",
			"Disables an AMFP TeslaPig's easy escape behavior.",
			eScriptNodeCat_Enemies,
			{
				MakeParam("enemy", "TeslaPig Entity", eScriptParam_MapEntity, "tesla_1"),
				MakeParam("disabled", "Disable Easy Escape", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("ForceTeslaPigSighting", "Force TeslaPig Sighting [AMFP]",
			"Forces an AMFP TeslaPig to manifest/sight the player.",
			eScriptNodeCat_Enemies,
			{
				MakeParam("enemy", "TeslaPig Entity", eScriptParam_MapEntity, "tesla_1")
			}));

		// ================================================================
		// 7. SCREEN OVERLAYS (VANILLA & FC GRAPHICS)
		// ================================================================
		v.push_back(MakeActionDef("OverlayBloodSplat", "Blood / Claw Overlay [Vanilla]",
			"Triggers Amnesia's native full-screen Blood Splatter, Claw Marks, or Slash overlay (0 damage = pure visual overlay!).",
			eScriptNodeCat_Overlays,
			{
				MakeParam("style", "Splatter Style", eScriptParam_Enum, "BloodSplat", "BloodSplat|Claws|Slash"),
				MakeParam("damage", "Damage (0 = Visual Only)", eScriptParam_Float, "0.0"),
				MakeParam("spin_head", "Spin Player Head", eScriptParam_Bool, "false"),
				MakeParam("lethal", "Can Kill Player", eScriptParam_Bool, "false")
			}));

		v.push_back(MakeActionDef("OverlayScreenFlash", "White Screen Flash [Vanilla]",
			"Flashes the entire screen bright white (great for lightning, jump scares, or flashback cuts).",
			eScriptNodeCat_Overlays,
			{
				MakeParam("fade_in", "Fade In (sec)", eScriptParam_Float, "0.15"),
				MakeParam("hold", "Hold Peak (sec)", eScriptParam_Float, "0.35"),
				MakeParam("fade_out", "Fade Out (sec)", eScriptParam_Float, "1.2")
			}));

		v.push_back(MakeActionDef("OverlayEmotionFlash", "Memory Emotion Flash [Vanilla]",
			"Plays Amnesia's full-screen blinding memory flash with localized .lang text and optional sound.",
			eScriptNodeCat_Overlays,
			{
				MakeParam("category", "Lang Category", eScriptParam_LangCategory, "Messages"),
				MakeParam("entry", "Lang Entry", eScriptParam_LangEntry, "Memory_Flash_1"),
				MakeParam("sound", "Sound File (.snt)", eScriptParam_String, "scare_tingeling.snt")
			}));

		v.push_back(MakeActionDef("OverlayBlackBars", "Cinematic Black Bars [FC/Aspect]",
			"Toggles cinematic widescreen black bars (FC Toolhub_BlackBars insanity event + optional vanilla aspect & crosshair hide).",
			eScriptNodeCat_Overlays,
			{
				MakeParam("enable", "Enable Black Bars", eScriptParam_Bool, "true"),
				MakeParam("hide_crosshair", "Hide Crosshair", eScriptParam_Bool, "true"),
				MakeParam("vanilla_aspect", "Vanilla Aspect Fallback", eScriptParam_Bool, "true")
			}));

		v.push_back(MakeActionDef("OverlayMask", "Screen Mask / Vignette [FC]",
			"Activates a full-screen alpha mask (DarkVignette, Keyhole, GasMask, Binoculars, or Custom FC event name).",
			eScriptNodeCat_Overlays,
			{
				MakeParam("mask_style", "Mask Preset", eScriptParam_Enum, "DarkVignette", "DarkVignette|Keyhole|GasMask|Binoculars|Custom"),
				MakeParam("custom_event", "Custom Event Name", eScriptParam_String, "Toolhub_CustomMask"),
				MakeParam("vanilla_blur", "Vanilla Blur Boost", eScriptParam_Bool, "false")
			}));

		v.push_back(MakeActionDef("OverlayStopAll", "Clear Active Overlays",
			"Stops any running overlay insanity event, restores normal aspect ratio, radial blur, and crosshair.",
			eScriptNodeCat_Overlays,
			{
				MakeParam("restore_crosshair", "Restore Crosshair", eScriptParam_Bool, "true")
			}));

		// Strictly group all nodes by category while preserving curated order inside each category!
		std::stable_sort(v.begin(), v.end(), [](const cScriptNodeDef& a, const cScriptNodeDef& b) {
			return (int)a.mCategory < (int)b.mCategory;
		});

		return v;
	}

	struct cTemplateMeta
	{
		const wchar_t* mpName;
		const wchar_t* mpDesc;
	};

	static const cTemplateMeta kTemplates[] = {
		{ L"Key Unlocks Door",     L"Use a key on a SwingDoor -> Unlock, consume key, play sound & complete quest" },
		{ L"Area Scare Sequence",  L"Player enters area -> Scare sound + sanity damage + LookAt -> Delay -> StopLookAt" },
		{ L"Timed Door Slam",      L"Player enters area -> Slam sound + push SwingDoor shut -> Delay -> Screen message" },
		{ L"Enemy Patrol Spawn",   L"Player enters area -> Spawn enemy + assign 2 PathNodes + play chase/tension music" },
		{ L"Locked Door Message",  L"Player interacts with door -> Show .lang message + play locked rattle sound" },
		{ L"Multi-Action Trigger", L"Player enters area -> Fan out to Unlock Door, Give Item & Activate Entity at once!" },
	};
	static const int kTemplateCount = 6;
}

//--------------------------------------------------------------------

cScriptNodeGraph::cScriptNodeGraph()
{
	mlNextId = 1;
	mlNextGroupId = 1;
	mbDebugTraceEnabled = false;
}

void cScriptNodeGraph::Clear()
{
	mvNodes.clear();
	mvLinks.clear();
	mvGroups.clear();
	mlNextId = 1;
	mlNextGroupId = 1;
	mbDebugTraceEnabled = false;
}

//--------------------------------------------------------------------
// Catalog & Metadata
//--------------------------------------------------------------------

const std::vector<cScriptNodeDef>& cScriptNodeGraph::GetNodeCatalog()
{
	static std::vector<cScriptNodeDef> vCatalog = BuildCatalog();
	return vCatalog;
}

const cScriptNodeDef* cScriptNodeGraph::FindNodeDef(const tString& asTypeId)
{
	const std::vector<cScriptNodeDef>& v = GetNodeCatalog();
	for(size_t i = 0; i < v.size(); ++i)
	{
		if(v[i].msTypeId == asTypeId)
			return &v[i];
	}
	return NULL;
}

const wchar_t* cScriptNodeGraph::GetCategoryLabel(eScriptNodeCategory aCat)
{
	switch(aCat)
	{
	case eScriptNodeCat_Events:          return L"Events & Triggers";
	case eScriptNodeCat_Player:          return L"Player & Lantern";
	case eScriptNodeCat_DoorsEntities:   return L"Doors, Keys & Entities";
	case eScriptNodeCat_AudioAtmosphere: return L"Audio, Lights & Scares";
	case eScriptNodeCat_MessagesQuests:  return L"Messages, Quests & Saves";
	case eScriptNodeCat_FlowLogic:       return L"Flow, Vars & Conditions";
	case eScriptNodeCat_Enemies:         return L"Enemies & NPCs";
	case eScriptNodeCat_Overlays:        return L"Screen Overlays";
	default:                             return L"Other";
	}
}

cColor cScriptNodeGraph::GetCategoryAccentColor(eScriptNodeCategory aCat)
{
	switch(aCat)
	{
	case eScriptNodeCat_Events:          return cColor(0.863f, 0.255f, 0.345f, 1.0f); // Crimson
	case eScriptNodeCat_Player:          return cColor(0.180f, 0.780f, 0.560f, 1.0f); // Jade Mint
	case eScriptNodeCat_DoorsEntities:   return cColor(0.231f, 0.510f, 0.965f, 1.0f); // Studio Blue
	case eScriptNodeCat_AudioAtmosphere: return cColor(0.545f, 0.361f, 0.965f, 1.0f); // Violet
	case eScriptNodeCat_MessagesQuests:  return cColor(0.063f, 0.725f, 0.506f, 1.0f); // Emerald
	case eScriptNodeCat_FlowLogic:       return cColor(0.024f, 0.714f, 0.831f, 1.0f); // Cyan/Teal
	case eScriptNodeCat_Enemies:         return cColor(0.961f, 0.620f, 0.043f, 1.0f); // Amber/Orange
	case eScriptNodeCat_Overlays:        return cColor(0.920f, 0.300f, 0.620f, 1.0f); // Rose/Magenta
	default:                             return cColor(0.45f, 0.50f, 0.58f, 1.0f);
	}
}

const char* cScriptNodeGraph::GetCategoryIconName(eScriptNodeCategory aCat)
{
	switch(aCat)
	{
	case eScriptNodeCat_Events:          return "ui_node_event";
	case eScriptNodeCat_Player:          return "editmode_areas";
	case eScriptNodeCat_DoorsEntities:   return "ui_node_entity";
	case eScriptNodeCat_AudioAtmosphere: return "ui_node_audio";
	case eScriptNodeCat_MessagesQuests:  return "ui_node_message";
	case eScriptNodeCat_FlowLogic:       return "ui_node_flow";
	case eScriptNodeCat_Enemies:         return "ui_node_enemy";
	case eScriptNodeCat_Overlays:        return "ui_star";
	default:                             return "ui_node_flow";
	}
}

//--------------------------------------------------------------------
// Starter Templates
//--------------------------------------------------------------------

int cScriptNodeGraph::GetTemplateCount() { return kTemplateCount; }
const wchar_t* cScriptNodeGraph::GetTemplateName(int alIdx)
{
	return (alIdx >= 0 && alIdx < kTemplateCount) ? kTemplates[alIdx].mpName : L"";
}
const wchar_t* cScriptNodeGraph::GetTemplateDescription(int alIdx)
{
	return (alIdx >= 0 && alIdx < kTemplateCount) ? kTemplates[alIdx].mpDesc : L"";
}

int cScriptNodeGraph::SpawnTemplate(int alTemplateIdx, float afOriginX, float afOriginY)
{
	const float fStepX = 250.0f;
	int lFirstId = -1;
	auto AddId = [this](const char* apType, float x, float y) -> int
	{
		cScriptNode* p = AddNode(apType, x, y);
		return p ? p->mlId : -1;
	};
	auto SetP = [this](int id, size_t idx, const char* val)
	{
		cScriptNode* p = FindNode(id);
		if(p && idx < p->mvParamValues.size()) p->mvParamValues[idx] = val;
	};

	switch(alTemplateIdx)
	{
	case 0: // Key Unlocks Door
	{
		int id1 = AddId("OnUseItem", afOriginX, afOriginY);
		int id2 = AddId("UnlockSwingDoor", afOriginX + fStepX, afOriginY);
		int id3 = AddId("RemoveItem", afOriginX + fStepX * 2, afOriginY);
		int id4 = AddId("PlaySoundAtEntity", afOriginX + fStepX * 3, afOriginY);
		int id5 = AddId("CompleteQuest", afOriginX + fStepX * 4, afOriginY);
		if(id1 > 0 && id2 > 0 && id3 > 0 && id4 > 0 && id5 > 0)
		{
			lFirstId = id1;
			SetP(id4, 1, "unlock_door.snt");
			SetP(id4, 2, "mansion_door_1");
			Connect(id1, 0, id2);
			Connect(id2, 0, id3);
			Connect(id3, 0, id4);
			Connect(id4, 0, id5);
		}
		break;
	}
	case 1: // Area Scare Sequence
	{
		int id1 = AddId("OnPlayerCollide", afOriginX, afOriginY);
		int id2 = AddId("ReactScare", afOriginX + fStepX, afOriginY);
		int id3 = AddId("StartPlayerLookAt", afOriginX + fStepX * 2, afOriginY);
		int id4 = AddId("Delay", afOriginX + fStepX * 3, afOriginY);
		int id5 = AddId("StopPlayerLookAt", afOriginX + fStepX * 4, afOriginY);
		if(id1 > 0 && id2 > 0 && id3 > 0 && id4 > 0 && id5 > 0)
		{
			lFirstId = id1;
			SetP(id1, 0, "ScriptArea_Scare_1");
			SetP(id4, 0, "1.8");
			Connect(id1, 0, id2);
			Connect(id2, 0, id3);
			Connect(id3, 0, id4);
			Connect(id4, 0, id5);
		}
		break;
	}
	case 2: // Timed Door Slam
	{
		int id1 = AddId("OnPlayerCollide", afOriginX, afOriginY);
		int id2 = AddId("PlaySoundAtEntity", afOriginX + fStepX, afOriginY);
		int id3 = AddId("SwingDoorPush", afOriginX + fStepX * 2, afOriginY);
		int id4 = AddId("Delay", afOriginX + fStepX * 3, afOriginY);
		int id5 = AddId("SetMessage", afOriginX + fStepX * 4, afOriginY);
		if(id1 > 0 && id2 > 0 && id3 > 0 && id4 > 0 && id5 > 0)
		{
			lFirstId = id1;
			SetP(id2, 1, "scare_slam_door.snt");
			SetP(id2, 2, "mansion_door_1");
			SetP(id4, 0, "1.0");
			Connect(id1, 0, id2);
			Connect(id2, 0, id3);
			Connect(id3, 0, id4);
			Connect(id4, 0, id5);
		}
		break;
	}
	case 3: // Enemy Patrol Spawn
	{
		int id1 = AddId("OnPlayerCollide", afOriginX, afOriginY);
		int id2 = AddId("ActivateEnemy", afOriginX + fStepX, afOriginY);
		int id3 = AddId("AddEnemyPatrolNode", afOriginX + fStepX * 2, afOriginY);
		int id4 = AddId("AddEnemyPatrolNode", afOriginX + fStepX * 3, afOriginY);
		int id5 = AddId("PlayMusic", afOriginX + fStepX * 4, afOriginY);
		if(id1 > 0 && id2 > 0 && id3 > 0 && id4 > 0 && id5 > 0)
		{
			lFirstId = id1;
			SetP(id3, 1, "PathNodeArea_1");
			SetP(id4, 1, "PathNodeArea_2");
			Connect(id1, 0, id2);
			Connect(id2, 0, id3);
			Connect(id3, 0, id4);
			Connect(id4, 0, id5);
		}
		break;
	}
	case 4: // Locked Door Message
	{
		int id1 = AddId("OnInteract", afOriginX, afOriginY);
		int id2 = AddId("SetMessage", afOriginX + fStepX, afOriginY);
		int id3 = AddId("PlayGuiSound", afOriginX + fStepX * 2, afOriginY);
		if(id1 > 0 && id2 > 0 && id3 > 0)
		{
			lFirstId = id1;
			SetP(id2, 0, "Messages");
			SetP(id2, 1, "DoorLocked");
			SetP(id3, 0, "locked_door.snt");
			Connect(id1, 0, id2);
			Connect(id2, 0, id3);
		}
		break;
	}
	case 5: // Multi-Action Trigger (Fan-Out)
	{
		int id1 = AddId("OnPlayerCollide", afOriginX, afOriginY + 120.0f);
		int id2 = AddId("UnlockSwingDoor", afOriginX + fStepX + 30.0f, afOriginY);
		int id3 = AddId("GiveItemFromFile", afOriginX + fStepX + 30.0f, afOriginY + 120.0f);
		int id4 = AddId("SetEntityActive", afOriginX + fStepX + 30.0f, afOriginY + 240.0f);
		if(id1 > 0 && id2 > 0 && id3 > 0 && id4 > 0)
		{
			lFirstId = id1;
			Connect(id1, 0, id2);
			Connect(id1, 0, id3);
			Connect(id1, 0, id4);
		}
		break;
	}
	}

	return lFirstId;
}

//--------------------------------------------------------------------
// Node & Link CRUD
//--------------------------------------------------------------------

cScriptNode* cScriptNodeGraph::AddNode(const tString& asTypeId, float afX, float afY)
{
	const cScriptNodeDef* pDef = FindNodeDef(asTypeId);
	if(pDef == NULL) return NULL;

	cScriptNode node;
	node.mlId = mlNextId++;
	node.msTypeId = pDef->msTypeId;
	node.mfX = afX;
	node.mfY = afY;
	node.mvParamValues.reserve(pDef->mvParams.size());
	for(size_t i = 0; i < pDef->mvParams.size(); ++i)
		node.mvParamValues.push_back(pDef->mvParams[i].msDefaultValue);

	mvNodes.push_back(node);
	return &mvNodes.back();
}

cScriptNode* cScriptNodeGraph::AddNodeForMapObject(const tString& asObjName, const tString& asObjCategory, float afX, float afY)
{
	tString sLowerName = cString::ToLowerCase(asObjName);
	tString sTypeId = "SetEntityActive";
	int lTargetParamIdx = 0;

	if(asObjCategory == "Area" || asObjCategory == "Areas")
	{
		sTypeId = "OnPlayerCollide";
		lTargetParamIdx = 0;
	}
	else if(asObjCategory == "Light" || asObjCategory == "Lights")
	{
		sTypeId = "FadeLightTo";
		lTargetParamIdx = 0;
	}
	else if(asObjCategory == "Sound" || asObjCategory == "Sounds")
	{
		sTypeId = "StopSound";
		lTargetParamIdx = 0;
	}
	else if(sLowerName.find("pathnode") != tString::npos)
	{
		sTypeId = "AddEnemyPatrolNode";
		lTargetParamIdx = 1;
	}
	else if(sLowerName.find("key") != tString::npos || sLowerName.find("note_") != tString::npos ||
			sLowerName.find("tinderbox") != tString::npos || sLowerName.find("oil") != tString::npos)
	{
		sTypeId = "OnPickup";
		lTargetParamIdx = 0;
	}
	else if(sLowerName.find("lever") != tString::npos || sLowerName.find("wheel") != tString::npos ||
			sLowerName.find("valve") != tString::npos)
	{
		sTypeId = "OnConnectionState";
		lTargetParamIdx = 0;
	}
	else if(sLowerName.find("level_wood") != tString::npos || sLowerName.find("level_cellar") != tString::npos ||
			sLowerName.find("level_dungeon") != tString::npos || sLowerName.find("level_cistern") != tString::npos)
	{
		sTypeId = "SetLevelDoorLocked";
		lTargetParamIdx = 0;
	}
	else if(sLowerName.find("door") != tString::npos || sLowerName.find("mansion_") != tString::npos ||
			sLowerName.find("castle_") != tString::npos || sLowerName.find("prison_") != tString::npos)
	{
		sTypeId = "UnlockSwingDoor";
		lTargetParamIdx = 0;
	}
	else if(sLowerName.find("candle") != tString::npos || sLowerName.find("torch") != tString::npos ||
			sLowerName.find("lamp") != tString::npos || sLowerName.find("chandelier") != tString::npos ||
			sLowerName.find("bonfire") != tString::npos)
	{
		sTypeId = "SetLampLit";
		lTargetParamIdx = 0;
	}
	else if(sLowerName.find("grunt") != tString::npos || sLowerName.find("brute") != tString::npos ||
			sLowerName.find("suitor") != tString::npos || sLowerName.find("waterlurker") != tString::npos ||
			sLowerName.find("enemy") != tString::npos)
	{
		sTypeId = "ActivateEnemy";
		lTargetParamIdx = 0;
	}
	else if(sLowerName.find("secret") != tString::npos || sLowerName.find("shelf") != tString::npos ||
			sLowerName.find("gate") != tString::npos || sLowerName.find("portcullis") != tString::npos)
	{
		sTypeId = "SetMoveObjectState";
		lTargetParamIdx = 0;
	}

	cScriptNode* pNode = AddNode(sTypeId, afX, afY);
	if(pNode && lTargetParamIdx >= 0 && lTargetParamIdx < (int)pNode->mvParamValues.size())
		pNode->mvParamValues[lTargetParamIdx] = asObjName;
	return pNode;
}

cScriptNode* cScriptNodeGraph::DuplicateNode(int alNodeId, float afOffsetX, float afOffsetY)
{
	const cScriptNode* pSrc = FindNode(alNodeId);
	if(pSrc == NULL) return NULL;

	tString sType = pSrc->msTypeId;
	float fX = pSrc->mfX + afOffsetX;
	float fY = pSrc->mfY + afOffsetY;
	std::vector<tString> vParams = pSrc->mvParamValues;

	cScriptNode* pCopy = AddNode(sType, fX, fY);
	if(pCopy)
	{
		if(pCopy->mvParamValues.size() == vParams.size())
			pCopy->mvParamValues = vParams;
		if(const cScriptNode* pOrig = FindNode(alNodeId))
		{
			pCopy->mfCustomW = pOrig->mfCustomW;
			pCopy->mfCustomH = pOrig->mfCustomH;
		}
	}
	return pCopy;
}

bool cScriptNodeGraph::RemoveNode(int alNodeId)
{
	bool bFound = false;
	for(size_t i = 0; i < mvNodes.size(); ++i)
	{
		if(mvNodes[i].mlId == alNodeId)
		{
			mvNodes.erase(mvNodes.begin() + i);
			bFound = true;
			break;
		}
	}
	if(!bFound) return false;

	for(size_t i = mvLinks.size(); i > 0; --i)
	{
		const cScriptNodeLink& l = mvLinks[i - 1];
		if(l.mlFromNodeId == alNodeId || l.mlToNodeId == alNodeId)
			mvLinks.erase(mvLinks.begin() + (i - 1));
	}

	RemoveNodeFromAllGroups(alNodeId);
	return true;
}

cScriptNode* cScriptNodeGraph::FindNode(int alNodeId)
{
	for(size_t i = 0; i < mvNodes.size(); ++i)
		if(mvNodes[i].mlId == alNodeId) return &mvNodes[i];
	return NULL;
}

const cScriptNode* cScriptNodeGraph::FindNode(int alNodeId) const
{
	for(size_t i = 0; i < mvNodes.size(); ++i)
		if(mvNodes[i].mlId == alNodeId) return &mvNodes[i];
	return NULL;
}

bool cScriptNodeGraph::Connect(int alFromNodeId, int alFromPinIdx, int alToNodeId)
{
	if(alFromNodeId == alToNodeId) return false;

	const cScriptNode* pFrom = FindNode(alFromNodeId);
	const cScriptNode* pTo = FindNode(alToNodeId);
	if(pFrom == NULL || pTo == NULL) return false;

	const cScriptNodeDef* pFromDef = FindNodeDef(pFrom->msTypeId);
	const cScriptNodeDef* pToDef = FindNodeDef(pTo->msTypeId);
	if(pFromDef == NULL || pToDef == NULL) return false;
	if(pToDef->mbIsEvent) return false; // Events have no input exec pin
	if(alFromPinIdx < 0 || alFromPinIdx >= (int)pFromDef->mvOutPinLabels.size()) return false;

	// Prevent exact duplicate link (supports multi-output fan-out to distinct targets!)
	for(size_t i = 0; i < mvLinks.size(); ++i)
	{
		if(mvLinks[i].mlFromNodeId == alFromNodeId &&
		   mvLinks[i].mlFromPinIdx == alFromPinIdx &&
		   mvLinks[i].mlToNodeId == alToNodeId)
		{
			return false;
		}
	}

	mvLinks.push_back(cScriptNodeLink(alFromNodeId, alFromPinIdx, alToNodeId));
	return true;
}

bool cScriptNodeGraph::DisconnectFromPin(int alFromNodeId, int alFromPinIdx)
{
	bool bRemoved = false;
	for(size_t i = mvLinks.size(); i > 0; --i)
	{
		if(mvLinks[i - 1].mlFromNodeId == alFromNodeId && mvLinks[i - 1].mlFromPinIdx == alFromPinIdx)
		{
			mvLinks.erase(mvLinks.begin() + (i - 1));
			bRemoved = true;
		}
	}
	return bRemoved;
}

bool cScriptNodeGraph::DisconnectIntoNode(int alToNodeId)
{
	bool bRemoved = false;
	for(size_t i = mvLinks.size(); i > 0; --i)
	{
		if(mvLinks[i - 1].mlToNodeId == alToNodeId)
		{
			mvLinks.erase(mvLinks.begin() + (i - 1));
			bRemoved = true;
		}
	}
	return bRemoved;
}

bool cScriptNodeGraph::RemoveLink(int alFromNodeId, int alFromPinIdx, int alToNodeId)
{
	for(size_t i = 0; i < mvLinks.size(); ++i)
	{
		if(mvLinks[i].mlFromNodeId == alFromNodeId &&
		   mvLinks[i].mlFromPinIdx == alFromPinIdx &&
		   mvLinks[i].mlToNodeId == alToNodeId)
		{
			mvLinks.erase(mvLinks.begin() + i);
			return true;
		}
	}
	return false;
}

int cScriptNodeGraph::GetTargetNodeForPin(int alFromNodeId, int alFromPinIdx) const
{
	std::vector<int> vTargets = GetTargetNodesForPin(alFromNodeId, alFromPinIdx);
	return vTargets.empty() ? -1 : vTargets[0];
}

std::vector<int> cScriptNodeGraph::GetTargetNodesForPin(int alFromNodeId, int alFromPinIdx) const
{
	std::vector<int> vOut;
	for(size_t i = 0; i < mvLinks.size(); ++i)
	{
		if(mvLinks[i].mlFromNodeId == alFromNodeId && mvLinks[i].mlFromPinIdx == alFromPinIdx)
			vOut.push_back(mvLinks[i].mlToNodeId);
	}
	// Sort fan-out execution order visually top-to-bottom (mfY), then left-to-right (mfX)
	if(vOut.size() > 1)
	{
		const cScriptNodeGraph* pSelf = this;
		std::stable_sort(vOut.begin(), vOut.end(), [pSelf](int a, int b)
		{
			const cScriptNode* pA = pSelf->FindNode(a);
			const cScriptNode* pB = pSelf->FindNode(b);
			if(pA == NULL || pB == NULL) return a < b;
			if(pA->mfY != pB->mfY) return pA->mfY < pB->mfY;
			return pA->mfX < pB->mfX;
		});
	}
	return vOut;
}

int cScriptNodeGraph::GetOutgoingLinkCount(int alFromNodeId, int alFromPinIdx) const
{
	int lCount = 0;
	for(size_t i = 0; i < mvLinks.size(); ++i)
	{
		if(mvLinks[i].mlFromNodeId == alFromNodeId && mvLinks[i].mlFromPinIdx == alFromPinIdx)
			++lCount;
	}
	return lCount;
}

//--------------------------------------------------------------------
// Blender-Style Node Groups / Frames
//--------------------------------------------------------------------

cScriptNodeGroup* cScriptNodeGraph::CreateGroup(const tString& asTitle, const std::vector<int>& avNodeIds, const cColor& aColor)
{
	cScriptNodeGroup grp;
	grp.mlId = mlNextGroupId++;
	grp.msTitle = asTitle.empty() ? ("Group " + cString::ToString(grp.mlId)) : asTitle;
	grp.mColor = aColor;

	for(size_t i = 0; i < avNodeIds.size(); ++i)
	{
		int lId = avNodeIds[i];
		if(FindNode(lId) == NULL) continue;
		RemoveNodeFromAllGroups(lId);
		if(std::find(grp.mvMemberNodeIds.begin(), grp.mvMemberNodeIds.end(), lId) == grp.mvMemberNodeIds.end())
			grp.mvMemberNodeIds.push_back(lId);
	}

	mvGroups.push_back(grp);
	return &mvGroups.back();
}

bool cScriptNodeGraph::RemoveGroup(int alGroupId, bool abAlsoRemoveNodes)
{
	for(size_t i = 0; i < mvGroups.size(); ++i)
	{
		if(mvGroups[i].mlId == alGroupId)
		{
			std::vector<int> vMembers = mvGroups[i].mvMemberNodeIds;
			mvGroups.erase(mvGroups.begin() + i);
			if(abAlsoRemoveNodes)
			{
				for(size_t m = 0; m < vMembers.size(); ++m)
					RemoveNode(vMembers[m]);
			}
			return true;
		}
	}
	return false;
}

cScriptNodeGroup* cScriptNodeGraph::FindGroup(int alGroupId)
{
	for(size_t i = 0; i < mvGroups.size(); ++i)
		if(mvGroups[i].mlId == alGroupId) return &mvGroups[i];
	return NULL;
}

const cScriptNodeGroup* cScriptNodeGraph::FindGroup(int alGroupId) const
{
	for(size_t i = 0; i < mvGroups.size(); ++i)
		if(mvGroups[i].mlId == alGroupId) return &mvGroups[i];
	return NULL;
}

cScriptNodeGroup* cScriptNodeGraph::FindGroupForNode(int alNodeId)
{
	for(size_t i = 0; i < mvGroups.size(); ++i)
	{
		const std::vector<int>& v = mvGroups[i].mvMemberNodeIds;
		if(std::find(v.begin(), v.end(), alNodeId) != v.end())
			return &mvGroups[i];
	}
	return NULL;
}

bool cScriptNodeGraph::AddNodeToGroup(int alGroupId, int alNodeId)
{
	if(FindNode(alNodeId) == NULL) return false;
	RemoveNodeFromAllGroups(alNodeId);
	cScriptNodeGroup* pGrp = FindGroup(alGroupId);
	if(pGrp == NULL) return false;
	pGrp->mvMemberNodeIds.push_back(alNodeId);
	return true;
}

void cScriptNodeGraph::RemoveNodeFromAllGroups(int alNodeId)
{
	for(size_t i = 0; i < mvGroups.size(); ++i)
	{
		std::vector<int>& v = mvGroups[i].mvMemberNodeIds;
		v.erase(std::remove(v.begin(), v.end(), alNodeId), v.end());
	}
}

//--------------------------------------------------------------------
// AngelScript Formatting Helpers
//--------------------------------------------------------------------

tString cScriptNodeGraph::GetParam(const cScriptNode& aNode, int alIdx, const char* apFallback)
{
	if(alIdx >= 0 && alIdx < (int)aNode.mvParamValues.size())
		return aNode.mvParamValues[alIdx];
	return apFallback ? apFallback : "";
}

tString cScriptNodeGraph::EscapeAsString(const tString& asRaw)
{
	tString s = "\"";
	for(size_t i = 0; i < asRaw.size(); ++i)
	{
		char c = asRaw[i];
		if(c == '\\') s += "\\\\";
		else if(c == '"') s += "\\\"";
		else if(c == '\r' || c == '\n') continue;
		else s.push_back(c);
	}
	s += "\"";
	return s;
}

tString cScriptNodeGraph::FormatFloatLiteral(const tString& asRaw, const char* apFallback)
{
	tString s = asRaw;
	// Trim spaces
	size_t a = 0;
	while(a < s.size() && (s[a] == ' ' || s[a] == '\t')) ++a;
	size_t b = s.size();
	while(b > a && (s[b - 1] == ' ' || s[b - 1] == '\t')) --b;
	s = s.substr(a, b - a);
	if(s.empty()) return apFallback;

	char* pEnd = NULL;
	double dVal = strtod(s.c_str(), &pEnd);
	if(pEnd == s.c_str() || !std::isfinite(dVal)) return apFallback;

	char buf[64];
	snprintf(buf, sizeof(buf), "%.4g", dVal);
	tString sOut(buf);
	if(sOut.find('.') == tString::npos && sOut.find('e') == tString::npos && sOut.find('E') == tString::npos)
		sOut += ".0";
	sOut += "f";
	return sOut;
}

tString cScriptNodeGraph::FormatIntLiteral(const tString& asRaw, const char* apFallback)
{
	// Extract leading integer (handles enum values like "1 (Enter)" or "-1 (Min)")
	char* pEnd = NULL;
	long lVal = strtol(asRaw.c_str(), &pEnd, 10);
	if(pEnd == asRaw.c_str()) return apFallback;
	return cString::ToString((int)lVal);
}

tString cScriptNodeGraph::FormatBoolLiteral(const tString& asRaw, bool abFallback)
{
	tString sLow = cString::ToLowerCase(asRaw);
	if(sLow == "true" || sLow == "1" || sLow == "yes") return "true";
	if(sLow == "false" || sLow == "0" || sLow == "no") return "false";
	return abFallback ? "true" : "false";
}

//--------------------------------------------------------------------
// HPS Compiler
//--------------------------------------------------------------------

void cScriptNodeGraph::EmitSingleAction(const cScriptNode& aNode, const cScriptNodeDef& aDef,
										const tString& asIndent, const tString& asTab,
										tString& asOutBody, tString& asOutExtraFuncs,
										int& alDelayCounter, std::set<int>& asetVisited) const
{
	const tString& T = aNode.msTypeId;
	const tString& ind = asIndent;

	// Live Amnesia Dev Mode Trace injection when Debug Trace Mode is enabled!
	if(mbDebugTraceEnabled && T != "Reroute" && T != "StickyNote" && T != "AddDebugMessage")
	{
		tString sTag = "[Node #" + cString::ToString(aNode.mlId) + "] " + aDef.msTitle;
		if(!aNode.mvParamValues.empty() && !aNode.mvParamValues[0].empty())
		{
			tString sP0 = aNode.mvParamValues[0];
			if(sP0.size() > 24) sP0 = sP0.substr(0, 22) + "..";
			sTag += " (" + sP0 + ")";
		}
		asOutBody += ind + "AddDebugMessage(" + EscapeAsString(sTag) + ", false);\n";
	}

	// ---- DOORS, KEYS & ENTITIES ----
	if(T == "UnlockSwingDoor")
	{
		asOutBody += ind + "SetSwingDoorLocked(" + EscapeAsString(GetParam(aNode, 0)) + ", "
				  + FormatBoolLiteral(GetParam(aNode, 1), false) + ", "
				  + FormatBoolLiteral(GetParam(aNode, 2), true) + ");\n";
	}
	else if(T == "SwingDoorPush")
	{
		tString sDoor = EscapeAsString(GetParam(aNode, 0));
		asOutBody += ind + "SetSwingDoorDisableAutoClose(" + sDoor + ", true);\n";
		asOutBody += ind + "SetSwingDoorClosed(" + sDoor + ", false, false);\n";
		asOutBody += ind + "AddPropForce(" + sDoor + ", "
				  + FormatFloatLiteral(GetParam(aNode, 1), "0.0f") + ", "
				  + FormatFloatLiteral(GetParam(aNode, 2), "0.0f") + ", "
				  + FormatFloatLiteral(GetParam(aNode, 3), "800.0f") + ", \"world\");\n";
	}
	else if(T == "DoorGentleMove")
	{
		tString sDoor = EscapeAsString(GetParam(aNode, 0));
		tString sMode = GetParam(aNode, 1, "Open");
		float fForceMag = fabsf(cString::ToFloat(GetParam(aNode, 2, "180").c_str(), 180.0f));
		if(!std::isfinite(fForceMag)) fForceMag = 180.0f;
		tString sForce = FormatFloatLiteral(cString::ToString(fForceMag), "180.0f");
		bool bNoAuto = (FormatBoolLiteral(GetParam(aNode, 3), true) == "true");
		if(sMode == "Close Gently")
		{
			asOutBody += ind + "SetSwingDoorDisableAutoClose(" + sDoor + ", false);\n";
			asOutBody += ind + "AddPropForce(" + sDoor + ", 0.0f, 0.0f, -" + sForce + ", \"local\");\n";
		}
		else
		{
			tString sSign = (sMode == "Open Reverse") ? "-" : "";
			asOutBody += ind + "SetSwingDoorDisableAutoClose(" + sDoor + ", " + (bNoAuto ? "true" : "false") + ");\n";
			asOutBody += ind + "SetSwingDoorClosed(" + sDoor + ", false, false);\n";
			asOutBody += ind + "AddPropForce(" + sDoor + ", 0.0f, 0.0f, " + sSign + sForce + ", \"local\");\n";
		}
	}
	else if(T == "SetLevelDoorLocked")
	{
		asOutBody += ind + "SetLevelDoorLocked(" + EscapeAsString(GetParam(aNode, 0)) + ", "
				  + FormatBoolLiteral(GetParam(aNode, 1), false) + ");\n";
	}
	else if(T == "SetEntityActive")
	{
		asOutBody += ind + "SetEntityActive(" + EscapeAsString(GetParam(aNode, 0)) + ", "
				  + FormatBoolLiteral(GetParam(aNode, 1), true) + ");\n";
	}
	else if(T == "SetLampLit")
	{
		asOutBody += ind + "SetLampLit(" + EscapeAsString(GetParam(aNode, 0)) + ", "
				  + FormatBoolLiteral(GetParam(aNode, 1), true) + ", "
				  + FormatBoolLiteral(GetParam(aNode, 2), true) + ");\n";
	}
	else if(T == "GiveItemFromFile")
	{
		asOutBody += ind + "GiveItemFromFile(" + EscapeAsString(GetParam(aNode, 0)) + ", "
				  + EscapeAsString(GetParam(aNode, 1)) + ");\n";
	}
	else if(T == "RemoveItem")
	{
		asOutBody += ind + "RemoveItem(" + EscapeAsString(GetParam(aNode, 0)) + ");\n";
	}
	else if(T == "SetMoveObjectState")
	{
		asOutBody += ind + "SetMoveObjectState(" + EscapeAsString(GetParam(aNode, 0)) + ", "
				  + FormatFloatLiteral(GetParam(aNode, 1), "1.0f") + ");\n";
	}
	else if(T == "AddPropForce")
	{
		asOutBody += ind + "AddPropForce(" + EscapeAsString(GetParam(aNode, 0)) + ", "
				  + FormatFloatLiteral(GetParam(aNode, 1), "0.0f") + ", "
				  + FormatFloatLiteral(GetParam(aNode, 2), "0.0f") + ", "
				  + FormatFloatLiteral(GetParam(aNode, 3), "500.0f") + ", "
				  + EscapeAsString(GetParam(aNode, 4, "world")) + ");\n";
	}
	else if(T == "AddPropImpulse")
	{
		asOutBody += ind + "AddPropImpulse(" + EscapeAsString(GetParam(aNode, 0)) + ", "
				  + FormatFloatLiteral(GetParam(aNode, 1), "0.0f") + ", "
				  + FormatFloatLiteral(GetParam(aNode, 2), "2.0f") + ", "
				  + FormatFloatLiteral(GetParam(aNode, 3), "4.0f") + ", "
				  + EscapeAsString(GetParam(aNode, 4, "world")) + ");\n";
	}
	else if(T == "SetPropHealth")
	{
		asOutBody += ind + "SetPropHealth(" + EscapeAsString(GetParam(aNode, 0)) + ", "
				  + FormatFloatLiteral(GetParam(aNode, 1), "0.0f") + ");\n";
	}
	else if(T == "SetPlayerActive")
	{
		asOutBody += ind + "SetPlayerActive(" + FormatBoolLiteral(GetParam(aNode, 0), false) + ");\n";
	}
	else if(T == "ChangeMap")
	{
		asOutBody += ind + "ChangeMap(" + EscapeAsString(GetParam(aNode, 0)) + ", "
				  + EscapeAsString(GetParam(aNode, 1)) + ", "
				  + EscapeAsString(GetParam(aNode, 2)) + ", "
				  + EscapeAsString(GetParam(aNode, 3)) + ");\n";
	}
	// ---- AUDIO, LIGHTS & SCARES ----
	else if(T == "PlaySoundAtEntity")
	{
		asOutBody += ind + "PlaySoundAtEntity(" + EscapeAsString(GetParam(aNode, 0)) + ", "
				  + EscapeAsString(GetParam(aNode, 1)) + ", "
				  + EscapeAsString(GetParam(aNode, 2, "Player")) + ", "
				  + FormatFloatLiteral(GetParam(aNode, 3), "0.0f") + ", "
				  + FormatBoolLiteral(GetParam(aNode, 4), false) + ");\n";
	}
	else if(T == "PlayGuiSound")
	{
		asOutBody += ind + "PlayGuiSound(" + EscapeAsString(GetParam(aNode, 0)) + ", "
				  + FormatFloatLiteral(GetParam(aNode, 1), "1.0f") + ");\n";
	}
	else if(T == "StopSound")
	{
		asOutBody += ind + "StopSound(" + EscapeAsString(GetParam(aNode, 0)) + ", "
				  + FormatFloatLiteral(GetParam(aNode, 1), "1.0f") + ");\n";
	}
	else if(T == "PlayMusic")
	{
		asOutBody += ind + "PlayMusic(" + EscapeAsString(GetParam(aNode, 0)) + ", "
				  + FormatBoolLiteral(GetParam(aNode, 1), true) + ", "
				  + FormatFloatLiteral(GetParam(aNode, 2), "0.8f") + ", "
				  + FormatFloatLiteral(GetParam(aNode, 3), "2.0f") + ", "
				  + FormatIntLiteral(GetParam(aNode, 4), "1") + ", "
				  + FormatBoolLiteral(GetParam(aNode, 5), true) + ");\n";
	}
	else if(T == "StopMusic")
	{
		asOutBody += ind + "StopMusic(" + FormatFloatLiteral(GetParam(aNode, 0), "2.0f") + ", "
				  + FormatIntLiteral(GetParam(aNode, 1), "1") + ");\n";
	}
	else if(T == "FadeLightTo")
	{
		asOutBody += ind + "FadeLightTo(" + EscapeAsString(GetParam(aNode, 0)) + ", "
				  + FormatFloatLiteral(GetParam(aNode, 1), "1.0f") + ", "
				  + FormatFloatLiteral(GetParam(aNode, 2), "0.6f") + ", "
				  + FormatFloatLiteral(GetParam(aNode, 3), "0.3f") + ", "
				  + FormatFloatLiteral(GetParam(aNode, 4), "1.0f") + ", "
				  + FormatFloatLiteral(GetParam(aNode, 5), "-1.0f") + ", "
				  + FormatFloatLiteral(GetParam(aNode, 6), "1.5f") + ");\n";
	}
	else if(T == "SetLightVisible")
	{
		asOutBody += ind + "SetLightVisible(" + EscapeAsString(GetParam(aNode, 0)) + ", "
				  + FormatBoolLiteral(GetParam(aNode, 1), false) + ");\n";
	}
	else if(T == "CreateParticleAtEntity")
	{
		asOutBody += ind + "CreateParticleSystemAtEntity(" + EscapeAsString(GetParam(aNode, 0)) + ", "
				  + EscapeAsString(GetParam(aNode, 1)) + ", "
				  + EscapeAsString(GetParam(aNode, 2)) + ", "
				  + FormatBoolLiteral(GetParam(aNode, 3), false) + ");\n";
	}
	else if(T == "GiveSanityDamage")
	{
		asOutBody += ind + "GiveSanityDamage(" + FormatFloatLiteral(GetParam(aNode, 0), "15.0f") + ", "
				  + FormatBoolLiteral(GetParam(aNode, 1), true) + ");\n";
	}
	else if(T == "GiveSanityBoost")
	{
		if(cString::ToLowerCase(GetParam(aNode, 0)) == "full")
			asOutBody += ind + "GiveSanityBoost();\n";
		else
			asOutBody += ind + "GiveSanityBoostSmall();\n";
	}
	else if(T == "StartPlayerLookAt")
	{
		asOutBody += ind + "StartPlayerLookAt(" + EscapeAsString(GetParam(aNode, 0)) + ", "
				  + FormatFloatLiteral(GetParam(aNode, 1), "3.0f") + ", "
				  + FormatFloatLiteral(GetParam(aNode, 2), "5.0f") + ", \"\");\n";
	}
	else if(T == "StopPlayerLookAt")
	{
		asOutBody += ind + "StopPlayerLookAt();\n";
	}
	else if(T == "StartScreenShake")
	{
		asOutBody += ind + "StartScreenShake(" + FormatFloatLiteral(GetParam(aNode, 0), "0.06f") + ", "
				  + FormatFloatLiteral(GetParam(aNode, 1), "0.8f") + ", "
				  + FormatFloatLiteral(GetParam(aNode, 2), "0.1f") + ", "
				  + FormatFloatLiteral(GetParam(aNode, 3), "0.4f") + ");\n";
	}
	else if(T == "FadeOutScreen")
	{
		asOutBody += ind + "FadeOut(" + FormatFloatLiteral(GetParam(aNode, 0), "1.5f") + ");\n";
	}
	else if(T == "FadeInScreen")
	{
		asOutBody += ind + "FadeIn(" + FormatFloatLiteral(GetParam(aNode, 0), "1.5f") + ");\n";
	}
	else if(T == "FadeImageTrail")
	{
		asOutBody += ind + "FadeImageTrailTo(" + FormatFloatLiteral(GetParam(aNode, 0), "1.2f") + ", "
				  + FormatFloatLiteral(GetParam(aNode, 1), "1.0f") + ");\n";
	}
	else if(T == "ReactScare")
	{
		asOutBody += ind + "PlayGuiSound(" + EscapeAsString(GetParam(aNode, 0, "react_scare.snt")) + ", 1.0f);\n";
		asOutBody += ind + "GiveSanityDamage(" + FormatFloatLiteral(GetParam(aNode, 1), "15.0f") + ", true);\n";
		asOutBody += ind + "StartScreenShake(" + FormatFloatLiteral(GetParam(aNode, 2), "0.05f") + ", 0.6f, 0.1f, 0.3f);\n";
	}
	// ---- MESSAGES, QUESTS & NOTES ----
	else if(T == "SetMessage")
	{
		asOutBody += ind + "SetMessage(" + EscapeAsString(GetParam(aNode, 0)) + ", "
				  + EscapeAsString(GetParam(aNode, 1)) + ", "
				  + FormatFloatLiteral(GetParam(aNode, 2), "3.0f") + ");\n";
	}
	else if(T == "AddQuest")
	{
		asOutBody += ind + "AddQuest(" + EscapeAsString(GetParam(aNode, 0)) + ", "
				  + EscapeAsString(GetParam(aNode, 1)) + ");\n";
	}
	else if(T == "CompleteQuest")
	{
		asOutBody += ind + "CompleteQuest(" + EscapeAsString(GetParam(aNode, 0)) + ", "
				  + EscapeAsString(GetParam(aNode, 1)) + ");\n";
	}
	else if(T == "GiveHint")
	{
		asOutBody += ind + "GiveHint(" + EscapeAsString(GetParam(aNode, 0)) + ", "
				  + EscapeAsString(GetParam(aNode, 1)) + ", "
				  + EscapeAsString(GetParam(aNode, 2)) + ", "
				  + FormatFloatLiteral(GetParam(aNode, 3), "6.0f") + ");\n";
	}
	else if(T == "SetDeathHint")
	{
		asOutBody += ind + "SetDeathHint(" + EscapeAsString(GetParam(aNode, 0)) + ", "
				  + EscapeAsString(GetParam(aNode, 1)) + ");\n";
	}
	else if(T == "AddNote")
	{
		asOutBody += ind + "AddNote(" + EscapeAsString(GetParam(aNode, 0)) + ", "
				  + EscapeAsString(GetParam(aNode, 1)) + ");\n";
	}
	else if(T == "AddDiary")
	{
		asOutBody += ind + "AddDiary(" + EscapeAsString(GetParam(aNode, 0)) + ", "
				  + EscapeAsString(GetParam(aNode, 1)) + ");\n";
	}
	else if(T == "AddDebugMessage")
	{
		asOutBody += ind + "AddDebugMessage(" + EscapeAsString(GetParam(aNode, 0)) + ", "
				  + FormatBoolLiteral(GetParam(aNode, 1), false) + ");\n";
	}
	// ---- FLOW, TIMERS & LOGIC ----
	else if(T == "Delay")
	{
		std::vector<int> vNext = GetTargetNodesForPin(aNode.mlId, 0);
		int lIdx = ++alDelayCounter;
		tString sTimerName = "th_delay_" + cString::ToString(lIdx);
		tString sFuncName  = "TH_Delay_" + cString::ToString(lIdx);
		asOutBody += ind + "AddTimer(" + EscapeAsString(sTimerName) + ", "
				  + FormatFloatLiteral(GetParam(aNode, 0), "1.5f") + ", "
				  + EscapeAsString(sFuncName) + ");\n";

		tString sDelayBody;
		if(!vNext.empty())
		{
			EmitPinTargets(aNode.mlId, 0, asTab, asTab, sDelayBody, asOutExtraFuncs, alDelayCounter, asetVisited);
		}
		asOutExtraFuncs += "\nvoid " + sFuncName + "(string &in asTimer)\n{\n" + sDelayBody + "}\n";
		return; // Delay consumes its own output pin via the generated callback
	}
	else if(T == "Sequence")
	{
		for(int p = 0; p < 3; ++p)
		{
			EmitPinTargets(aNode.mlId, p, asIndent, asTab, asOutBody, asOutExtraFuncs, alDelayCounter, asetVisited);
		}
		return;
	}
	else if(T == "SetLocalVarInt")
	{
		asOutBody += ind + "SetLocalVarInt(" + EscapeAsString(GetParam(aNode, 0)) + ", "
				  + FormatIntLiteral(GetParam(aNode, 1), "1") + ");\n";
	}
	else if(T == "AddLocalVarInt")
	{
		asOutBody += ind + "AddLocalVarInt(" + EscapeAsString(GetParam(aNode, 0)) + ", "
				  + FormatIntLiteral(GetParam(aNode, 1), "1") + ");\n";
	}
	else if(T == "IfLocalVarInt")
	{
		tString sOp = GetParam(aNode, 1, "==");
		if(sOp != "==" && sOp != "!=" && sOp != "<" && sOp != ">" && sOp != "<=" && sOp != ">=")
			sOp = "==";

		std::vector<int> vTrue  = GetTargetNodesForPin(aNode.mlId, 0);
		std::vector<int> vFalse = GetTargetNodesForPin(aNode.mlId, 1);

		asOutBody += ind + "if(GetLocalVarInt(" + EscapeAsString(GetParam(aNode, 0)) + ") " + sOp + " "
				  + FormatIntLiteral(GetParam(aNode, 2), "1") + ")\n" + ind + "{\n";
		if(!vTrue.empty())
			EmitPinTargets(aNode.mlId, 0, asIndent + asTab, asTab, asOutBody, asOutExtraFuncs, alDelayCounter, asetVisited);
		asOutBody += ind + "}\n";
		if(!vFalse.empty())
		{
			asOutBody += ind + "else\n" + ind + "{\n";
			EmitPinTargets(aNode.mlId, 1, asIndent + asTab, asTab, asOutBody, asOutExtraFuncs, alDelayCounter, asetVisited);
			asOutBody += ind + "}\n";
		}
		return;
	}
	else if(T == "RandomBranch")
	{
		std::vector<int> vA = GetTargetNodesForPin(aNode.mlId, 0);
		std::vector<int> vB = GetTargetNodesForPin(aNode.mlId, 1);

		asOutBody += ind + "if(RandInt(0, 1) == 0)\n" + ind + "{\n";
		if(!vA.empty())
			EmitPinTargets(aNode.mlId, 0, asIndent + asTab, asTab, asOutBody, asOutExtraFuncs, alDelayCounter, asetVisited);
		asOutBody += ind + "}\n";
		if(!vB.empty())
		{
			asOutBody += ind + "else\n" + ind + "{\n";
			EmitPinTargets(aNode.mlId, 1, asIndent + asTab, asTab, asOutBody, asOutExtraFuncs, alDelayCounter, asetVisited);
			asOutBody += ind + "}\n";
		}
		return;
	}
	else if(T == "StartEventSequence")
	{
		tString sEv = GetParam(aNode, 0);
		tString sFn;
		for(size_t i = 0; i < sEv.size(); ++i)
		{
			unsigned char c = (unsigned char)sEv[i];
			if(std::isalnum(c) || c == '_') sFn.push_back((char)c);
			else if(c == ' ' || c == '-') sFn.push_back('_');
		}
		if(sFn.empty()) sFn = "Event1";
		if(std::isdigit((unsigned char)sFn[0])) sFn = "Ev_" + sFn;
		asOutBody += ind + "StartEvent_" + sFn + "();\n";
	}
	else if(T == "StartTimer")
	{
		asOutBody += ind + "AddTimer(" + EscapeAsString(GetParam(aNode, 0)) + ", "
				  + FormatFloatLiteral(GetParam(aNode, 1), "2.0f") + ", "
				  + EscapeAsString(GetParam(aNode, 2)) + ");\n";
	}
	else if(T == "CustomCode")
	{
		tString sRaw = GetParam(aNode, 0);
		if(!sRaw.empty())
			asOutBody += ind + sRaw + "\n";
	}
	else if(T == "Reroute")
	{
		// Transparent pass-through: emits no code and forwards directly to connected outputs below
	}
	else if(T == "StickyNote")
	{
		return;
	}
	// ---- ENEMIES & AI ----
	else if(T == "ActivateEnemy")
	{
		asOutBody += ind + "SetEntityActive(" + EscapeAsString(GetParam(aNode, 0)) + ", "
				  + FormatBoolLiteral(GetParam(aNode, 1), true) + ");\n";
	}
	else if(T == "FadeEnemyToSmoke")
	{
		asOutBody += ind + "FadeEnemyToSmoke(" + EscapeAsString(GetParam(aNode, 0)) + ", "
				  + FormatBoolLiteral(GetParam(aNode, 1), true) + ");\n";
	}
	else if(T == "AddEnemyPatrolNode")
	{
		asOutBody += ind + "AddEnemyPatrolNode(" + EscapeAsString(GetParam(aNode, 0)) + ", "
				  + EscapeAsString(GetParam(aNode, 1)) + ", "
				  + FormatFloatLiteral(GetParam(aNode, 2), "0.0f") + ", "
				  + EscapeAsString(GetParam(aNode, 3)) + ");\n";
	}
	else if(T == "ClearEnemyPatrolNodes")
	{
		asOutBody += ind + "ClearEnemyPatrolNodes(" + EscapeAsString(GetParam(aNode, 0)) + ");\n";
	}
	else if(T == "ShowEnemyPlayerPosition")
	{
		asOutBody += ind + "ShowEnemyPlayerPosition(" + EscapeAsString(GetParam(aNode, 0)) + ");\n";
	}
	else if(T == "AlertEnemyOfPlayerPresence")
	{
		asOutBody += ind + "AlertEnemyOfPlayerPresence(" + EscapeAsString(GetParam(aNode, 0)) + ");\n";
	}
	else if(T == "SetEnemyDisableTriggers")
	{
		asOutBody += ind + "SetEnemyDisableTriggers(" + EscapeAsString(GetParam(aNode, 0)) + ", "
				  + FormatBoolLiteral(GetParam(aNode, 1), true) + ");\n";
	}
	// ---- SCREEN OVERLAYS ----
	else if(T == "OverlayBloodSplat")
	{
		asOutBody += ind + "GivePlayerDamage("
				  + FormatFloatLiteral(GetParam(aNode, 1), "0.0f") + ", "
				  + EscapeAsString(GetParam(aNode, 0, "BloodSplat")) + ", "
				  + FormatBoolLiteral(GetParam(aNode, 2), false) + ", "
				  + FormatBoolLiteral(GetParam(aNode, 3), false) + ");\n";
	}
	else if(T == "OverlayScreenFlash")
	{
		asOutBody += ind + "StartEffectFlash("
				  + FormatFloatLiteral(GetParam(aNode, 0), "0.15f") + ", "
				  + FormatFloatLiteral(GetParam(aNode, 1), "0.35f") + ", "
				  + FormatFloatLiteral(GetParam(aNode, 2), "1.2f") + ");\n";
	}
	else if(T == "OverlayEmotionFlash")
	{
		asOutBody += ind + "StartEffectEmotionFlash("
				  + EscapeAsString(GetParam(aNode, 0, "Messages")) + ", "
				  + EscapeAsString(GetParam(aNode, 1)) + ", "
				  + EscapeAsString(GetParam(aNode, 2)) + ");\n";
	}
	else if(T == "OverlayBlackBars")
	{
		bool bOn = (FormatBoolLiteral(GetParam(aNode, 0), true) == "true");
		bool bHideCross = (FormatBoolLiteral(GetParam(aNode, 1), true) == "true");
		bool bAspect = (FormatBoolLiteral(GetParam(aNode, 2), true) == "true");
		if(bOn)
		{
			if(bHideCross) asOutBody += ind + "ShowPlayerCrossHairIcons(false);\n";
			if(bAspect)    asOutBody += ind + "FadePlayerAspectMulTo(1.18f, 1.5f);\n";
			asOutBody += ind + "StartInsanityEvent(\"Toolhub_BlackBars\");\n";
		}
		else
		{
			asOutBody += ind + "StopCurrentInsanityEvent();\n";
			if(bAspect)    asOutBody += ind + "FadePlayerAspectMulTo(1.0f, 1.5f);\n";
			if(bHideCross) asOutBody += ind + "ShowPlayerCrossHairIcons(true);\n";
		}
	}
	else if(T == "OverlayMask")
	{
		tString sPreset = GetParam(aNode, 0, "DarkVignette");
		if(sPreset.empty()) sPreset = "DarkVignette";
		tString sEvName = (sPreset == "Custom") ? GetParam(aNode, 1, "Toolhub_CustomMask") : ("Toolhub_" + sPreset);
		if(sEvName.empty()) sEvName = "Toolhub_DarkVignette";
		asOutBody += ind + "StartInsanityEvent(" + EscapeAsString(sEvName) + ");\n";
		if(FormatBoolLiteral(GetParam(aNode, 2), false) == "true")
		{
			asOutBody += ind + "SetRadialBlurStartDist(0.32f);\n";
			asOutBody += ind + "FadeRadialBlurTo(0.08f, 2.0f);\n";
		}
	}
	else if(T == "OverlayStopAll")
	{
		asOutBody += ind + "StopCurrentInsanityEvent();\n";
		asOutBody += ind + "FadePlayerAspectMulTo(1.0f, 2.0f);\n";
		asOutBody += ind + "FadeRadialBlurTo(0.0f, 2.0f);\n";
		if(FormatBoolLiteral(GetParam(aNode, 0), true) == "true")
			asOutBody += ind + "ShowPlayerCrossHairIcons(true);\n";
	}
	// ---- PLAYER & LANTERN ----
	else if(T == "TeleportPlayer")
		asOutBody += ind + "TeleportPlayer(" + EscapeAsString(GetParam(aNode, 0)) + ");\n";
	else if(T == "SetPlayerPos")
		asOutBody += ind + "SetPlayerPos(" + FormatFloatLiteral(GetParam(aNode, 0), "0.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 1), "1.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 2), "0.0f") + ");\n";
	else if(T == "SetPlayerCrouching")
		asOutBody += ind + "SetPlayerCrouching(" + FormatBoolLiteral(GetParam(aNode, 0), true) + ");\n";
	else if(T == "ChangePlayerStateToNormal")
		asOutBody += ind + "ChangePlayerStateToNormal();\n";
	else if(T == "AddPlayerBodyForce")
		asOutBody += ind + "AddPlayerBodyForce(" + FormatFloatLiteral(GetParam(aNode, 0), "0.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 1), "0.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 2), "5000.0f") + ", " + FormatBoolLiteral(GetParam(aNode, 3), true) + ");\n";
	else if(T == "MovePlayerForward")
		asOutBody += ind + "MovePlayerForward(" + FormatFloatLiteral(GetParam(aNode, 0), "1.0f") + ");\n";
	else if(T == "ShowPlayerCrossHairIcons")
		asOutBody += ind + "ShowPlayerCrossHairIcons(" + FormatBoolLiteral(GetParam(aNode, 0), false) + ");\n";
	else if(T == "SetPlayerHealth")
		asOutBody += ind + "SetPlayerHealth(" + FormatFloatLiteral(GetParam(aNode, 0), "100.0f") + ");\n";
	else if(T == "AddPlayerHealth")
		asOutBody += ind + "AddPlayerHealth(" + FormatFloatLiteral(GetParam(aNode, 0), "25.0f") + ");\n";
	else if(T == "GivePlayerDamage")
		asOutBody += ind + "GivePlayerDamage(" + FormatFloatLiteral(GetParam(aNode, 0), "25.0f") + ", " + EscapeAsString(GetParam(aNode, 1, "BloodSplat")) + ", " + FormatBoolLiteral(GetParam(aNode, 2), true) + ", " + FormatBoolLiteral(GetParam(aNode, 3), true) + ");\n";
	else if(T == "SetPlayerSanity")
		asOutBody += ind + "SetPlayerSanity(" + FormatFloatLiteral(GetParam(aNode, 0), "100.0f") + ");\n";
	else if(T == "AddPlayerSanity")
		asOutBody += ind + "AddPlayerSanity(" + FormatFloatLiteral(GetParam(aNode, 0), "-15.0f") + ");\n";
	else if(T == "SetSanityDrainDisabled")
		asOutBody += ind + "SetSanityDrainDisabled(" + FormatBoolLiteral(GetParam(aNode, 0), true) + ");\n";
	else if(T == "SetPlayerLampOil")
		asOutBody += ind + "SetPlayerLampOil(" + FormatFloatLiteral(GetParam(aNode, 0), "100.0f") + ");\n";
	else if(T == "AddPlayerLampOil")
		asOutBody += ind + "AddPlayerLampOil(" + FormatFloatLiteral(GetParam(aNode, 0), "25.0f") + ");\n";
	else if(T == "SetLanternActive")
		asOutBody += ind + "SetLanternActive(" + FormatBoolLiteral(GetParam(aNode, 0), true) + ", " + FormatBoolLiteral(GetParam(aNode, 1), true) + ");\n";
	else if(T == "SetLanternDisabled")
		asOutBody += ind + "SetLanternDisabled(" + FormatBoolLiteral(GetParam(aNode, 0), true) + ");\n";
	else if(T == "FadePlayerFOVMulTo")
		asOutBody += ind + "FadePlayerFOVMulTo(" + FormatFloatLiteral(GetParam(aNode, 0), "0.7f") + ", " + FormatFloatLiteral(GetParam(aNode, 1), "2.0f") + ");\n";
	else if(T == "FadePlayerAspectMulTo")
		asOutBody += ind + "FadePlayerAspectMulTo(" + FormatFloatLiteral(GetParam(aNode, 0), "1.15f") + ", " + FormatFloatLiteral(GetParam(aNode, 1), "2.0f") + ");\n";
	else if(T == "FadePlayerRollTo")
		asOutBody += ind + "FadePlayerRollTo(" + FormatFloatLiteral(GetParam(aNode, 0), "35.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 1), "5.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 2), "15.0f") + ");\n";
	else if(T == "MovePlayerHeadPos")
		asOutBody += ind + "MovePlayerHeadPos(" + FormatFloatLiteral(GetParam(aNode, 0), "0.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 1), "-0.8f") + ", " + FormatFloatLiteral(GetParam(aNode, 2), "0.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 3), "2.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 4), "0.2f") + ");\n";
	else if(T == "SetPlayerMoveSpeedMul")
		asOutBody += ind + "SetPlayerMoveSpeedMul(" + FormatFloatLiteral(GetParam(aNode, 0), "0.6f") + ");\n";
	else if(T == "SetPlayerRunSpeedMul")
		asOutBody += ind + "SetPlayerRunSpeedMul(" + FormatFloatLiteral(GetParam(aNode, 0), "0.5f") + ");\n";
	else if(T == "SetPlayerLookSpeedMul")
		asOutBody += ind + "SetPlayerLookSpeedMul(" + FormatFloatLiteral(GetParam(aNode, 0), "0.5f") + ");\n";
	else if(T == "SetPlayerJumpForceMul")
		asOutBody += ind + "SetPlayerJumpForceMul(" + FormatFloatLiteral(GetParam(aNode, 0), "1.0f") + ");\n";
	else if(T == "SetPlayerJumpDisabled")
		asOutBody += ind + "SetPlayerJumpDisabled(" + FormatBoolLiteral(GetParam(aNode, 0), true) + ");\n";
	else if(T == "SetPlayerCrouchDisabled")
		asOutBody += ind + "SetPlayerCrouchDisabled(" + FormatBoolLiteral(GetParam(aNode, 0), true) + ");\n";
	else if(T == "SetPlayerFallDamageDisabled")
		asOutBody += ind + "SetPlayerFallDamageDisabled(" + FormatBoolLiteral(GetParam(aNode, 0), true) + ");\n";
	else if(T == "SetPlayerPermaDeathSound")
		asOutBody += ind + "SetPlayerPermaDeathSound(" + EscapeAsString(GetParam(aNode, 0)) + ");\n";
	else if(T == "DisableDeathStartSound")
		asOutBody += ind + "DisableDeathStartSound();\n";
	else if(T == "StartPlayerSpawnPS")
		asOutBody += ind + "StartPlayerSpawnPS(" + EscapeAsString(GetParam(aNode, 0)) + ");\n";
	else if(T == "StopPlayerSpawnPS")
		asOutBody += ind + "StopPlayerSpawnPS();\n";
	else if(T == "ExitInventory")
		asOutBody += ind + "ExitInventory();\n";
	else if(T == "SetInventoryDisabled")
		asOutBody += ind + "SetInventoryDisabled(" + FormatBoolLiteral(GetParam(aNode, 0), true) + ");\n";
	else if(T == "SetInventoryMessage")
		asOutBody += ind + "SetInventoryMessage(" + EscapeAsString(GetParam(aNode, 0)) + ", " + EscapeAsString(GetParam(aNode, 1)) + ", " + FormatFloatLiteral(GetParam(aNode, 2), "3.0f") + ");\n";
	// ---- ADDITIONAL ENTITIES, DOORS, PROPS, LEVERS, WHEELS, STICKY & ROPES ----
	else if(T == "SetEntityVisible")
		asOutBody += ind + "SetEntityVisible(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatBoolLiteral(GetParam(aNode, 1), false) + ");\n";
	else if(T == "SetEntityPos")
		asOutBody += ind + "SetEntityPos(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatFloatLiteral(GetParam(aNode, 1), "0.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 2), "0.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 3), "0.0f") + ");\n";
	else if(T == "SetEntityInteractionDisabled")
		asOutBody += ind + "SetEntityInteractionDisabled(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatBoolLiteral(GetParam(aNode, 1), true) + ");\n";
	else if(T == "SetEntityCustomFocusCrossHair")
		asOutBody += ind + "SetEntityCustomFocusCrossHair(" + EscapeAsString(GetParam(aNode, 0)) + ", " + EscapeAsString(GetParam(aNode, 1, "Grab")) + ");\n";
	else if(T == "CreateEntityAtArea")
		asOutBody += ind + "CreateEntityAtArea(" + EscapeAsString(GetParam(aNode, 0)) + ", " + EscapeAsString(GetParam(aNode, 1)) + ", " + EscapeAsString(GetParam(aNode, 2)) + ", " + FormatBoolLiteral(GetParam(aNode, 3), false) + ");\n";
	else if(T == "ReplaceEntity")
		asOutBody += ind + "ReplaceEntity(" + EscapeAsString(GetParam(aNode, 0)) + ", " + EscapeAsString(GetParam(aNode, 1)) + ", " + EscapeAsString(GetParam(aNode, 2)) + ", " + EscapeAsString(GetParam(aNode, 3)) + ", " + FormatBoolLiteral(GetParam(aNode, 4), false) + ");\n";
	else if(T == "PlaceEntityAtEntity")
		asOutBody += ind + "PlaceEntityAtEntity(" + EscapeAsString(GetParam(aNode, 0)) + ", " + EscapeAsString(GetParam(aNode, 1)) + ", " + EscapeAsString(GetParam(aNode, 2)) + ", " + FormatBoolLiteral(GetParam(aNode, 3), true) + ");\n";
	else if(T == "GiveItem")
		asOutBody += ind + "GiveItem(" + EscapeAsString(GetParam(aNode, 0)) + ", " + EscapeAsString(GetParam(aNode, 1, "Puzzle")) + ", " + EscapeAsString(GetParam(aNode, 2)) + ", " + EscapeAsString(GetParam(aNode, 3)) + ", " + FormatFloatLiteral(GetParam(aNode, 4), "1.0f") + ");\n";
	else if(T == "SetSwingDoorClosed")
		asOutBody += ind + "SetSwingDoorClosed(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatBoolLiteral(GetParam(aNode, 1), true) + ", " + FormatBoolLiteral(GetParam(aNode, 2), true) + ");\n";
	else if(T == "SetSwingDoorDisableAutoClose")
		asOutBody += ind + "SetSwingDoorDisableAutoClose(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatBoolLiteral(GetParam(aNode, 1), true) + ");\n";
	else if(T == "SetLevelDoorLockedSound")
		asOutBody += ind + "SetLevelDoorLockedSound(" + EscapeAsString(GetParam(aNode, 0)) + ", " + EscapeAsString(GetParam(aNode, 1)) + ");\n";
	else if(T == "SetLevelDoorLockedText")
		asOutBody += ind + "SetLevelDoorLockedText(" + EscapeAsString(GetParam(aNode, 0)) + ", " + EscapeAsString(GetParam(aNode, 1)) + ", " + EscapeAsString(GetParam(aNode, 2)) + ");\n";
	else if(T == "SetPropActiveAndFade")
		asOutBody += ind + "SetPropActiveAndFade(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatBoolLiteral(GetParam(aNode, 1), true) + ", " + FormatFloatLiteral(GetParam(aNode, 2), "1.5f") + ");\n";
	else if(T == "SetPropEffectActive")
		asOutBody += ind + "SetPropEffectActive(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatBoolLiteral(GetParam(aNode, 1), true) + ", " + FormatBoolLiteral(GetParam(aNode, 2), true) + ");\n";
	else if(T == "SetPropStaticPhysics")
		asOutBody += ind + "SetPropStaticPhysics(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatBoolLiteral(GetParam(aNode, 1), true) + ");\n";
	else if(T == "RotatePropToSpeed")
		asOutBody += ind + "RotatePropToSpeed(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatFloatLiteral(GetParam(aNode, 1), "2.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 2), "3.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 3), "0.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 4), "1.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 5), "0.0f") + ", " + FormatBoolLiteral(GetParam(aNode, 6), false) + ", " + EscapeAsString(GetParam(aNode, 7)) + ");\n";
	else if(T == "StopPropMovement")
		asOutBody += ind + "StopPropMovement(" + EscapeAsString(GetParam(aNode, 0)) + ");\n";
	else if(T == "AddPropHealth")
		asOutBody += ind + "AddPropHealth(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatFloatLiteral(GetParam(aNode, 1), "-50.0f") + ");\n";
	else if(T == "ResetProp")
		asOutBody += ind + "ResetProp(" + EscapeAsString(GetParam(aNode, 0)) + ");\n";
	else if(T == "PlayPropAnimation")
		asOutBody += ind + "PlayPropAnimation(" + EscapeAsString(GetParam(aNode, 0)) + ", " + EscapeAsString(GetParam(aNode, 1)) + ", " + FormatFloatLiteral(GetParam(aNode, 2), "0.25f") + ", " + FormatBoolLiteral(GetParam(aNode, 3), false) + ", " + EscapeAsString(GetParam(aNode, 4)) + ");\n";
	else if(T == "SetMoveObjectStateExt")
		asOutBody += ind + "SetMoveObjectStateExt(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatFloatLiteral(GetParam(aNode, 1), "1.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 2), "2.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 3), "2.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 4), "0.2f") + ", " + FormatBoolLiteral(GetParam(aNode, 5), true) + ");\n";
	else if(T == "AddBodyForce")
		asOutBody += ind + "AddBodyForce(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatFloatLiteral(GetParam(aNode, 1), "0.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 2), "0.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 3), "500.0f") + ", " + EscapeAsString(GetParam(aNode, 4, "world")) + ");\n";
	else if(T == "AddBodyImpulse")
		asOutBody += ind + "AddBodyImpulse(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatFloatLiteral(GetParam(aNode, 1), "0.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 2), "2.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 3), "4.0f") + ", " + EscapeAsString(GetParam(aNode, 4, "world")) + ");\n";
	else if(T == "BreakJoint")
		asOutBody += ind + "BreakJoint(" + EscapeAsString(GetParam(aNode, 0)) + ");\n";
	else if(T == "SetBodyMass")
		asOutBody += ind + "SetBodyMass(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatFloatLiteral(GetParam(aNode, 1), "5.0f") + ");\n";
	else if(T == "AttachPropToProp" || T == "AddAttachedPropToProp")
		asOutBody += ind + T + "(" + EscapeAsString(GetParam(aNode, 0)) + ", " + EscapeAsString(GetParam(aNode, 1)) + ", " + EscapeAsString(GetParam(aNode, 2)) + ", "
				  + FormatFloatLiteral(GetParam(aNode, 3), "0.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 4), "0.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 5), "0.0f") + ", "
				  + FormatFloatLiteral(GetParam(aNode, 6), "0.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 7), "0.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 8), "0.0f") + ");\n";
	else if(T == "RemoveAttachedPropFromProp")
		asOutBody += ind + "RemoveAttachedPropFromProp(" + EscapeAsString(GetParam(aNode, 0)) + ", " + EscapeAsString(GetParam(aNode, 1)) + ");\n";
	else if(T == "SetPropObjectStuckState")
		asOutBody += ind + "SetPropObjectStuckState(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatIntLiteral(GetParam(aNode, 1), "0") + ");\n";
	else if(T == "SetWheelAngle")
		asOutBody += ind + "SetWheelAngle(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatFloatLiteral(GetParam(aNode, 1), "90.0f") + ", " + FormatBoolLiteral(GetParam(aNode, 2), true) + ");\n";
	else if(T == "SetWheelStuckState")
		asOutBody += ind + "SetWheelStuckState(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatIntLiteral(GetParam(aNode, 1), "0") + ", " + FormatBoolLiteral(GetParam(aNode, 2), true) + ");\n";
	else if(T == "SetWheelInteractionDisablesStuck")
		asOutBody += ind + "SetWheelInteractionDisablesStuck(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatBoolLiteral(GetParam(aNode, 1), true) + ");\n";
	else if(T == "SetLeverStuckState")
		asOutBody += ind + "SetLeverStuckState(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatIntLiteral(GetParam(aNode, 1), "1") + ", " + FormatBoolLiteral(GetParam(aNode, 2), true) + ");\n";
	else if(T == "SetLeverInteractionDisablesStuck")
		asOutBody += ind + "SetLeverInteractionDisablesStuck(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatBoolLiteral(GetParam(aNode, 1), true) + ");\n";
	else if(T == "SetMultiSliderStuckState")
		asOutBody += ind + "SetMultiSliderStuckState(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatIntLiteral(GetParam(aNode, 1), "0") + ", " + FormatBoolLiteral(GetParam(aNode, 2), true) + ");\n";
	else if(T == "SetButtonSwitchedOn")
		asOutBody += ind + "SetButtonSwitchedOn(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatBoolLiteral(GetParam(aNode, 1), true) + ", " + FormatBoolLiteral(GetParam(aNode, 2), true) + ");\n";
	else if(T == "SetAllowStickyAreaAttachment")
		asOutBody += ind + "SetAllowStickyAreaAttachment(" + FormatBoolLiteral(GetParam(aNode, 0), true) + ");\n";
	else if(T == "AttachPropToStickyArea")
		asOutBody += ind + "AttachPropToStickyArea(" + EscapeAsString(GetParam(aNode, 0)) + ", " + EscapeAsString(GetParam(aNode, 1)) + ");\n";
	else if(T == "AttachBodyToStickyArea")
		asOutBody += ind + "AttachBodyToStickyArea(" + EscapeAsString(GetParam(aNode, 0)) + ", " + EscapeAsString(GetParam(aNode, 1)) + ");\n";
	else if(T == "DetachFromStickyArea")
		asOutBody += ind + "DetachFromStickyArea(" + EscapeAsString(GetParam(aNode, 0)) + ");\n";
	else if(T == "ConnectEntities")
		asOutBody += ind + "ConnectEntities(" + EscapeAsString(GetParam(aNode, 0)) + ", " + EscapeAsString(GetParam(aNode, 1)) + ", " + EscapeAsString(GetParam(aNode, 2)) + ", " + FormatBoolLiteral(GetParam(aNode, 3), false) + ", " + FormatIntLiteral(GetParam(aNode, 4), "0") + ", " + EscapeAsString(GetParam(aNode, 5)) + ");\n";
	else if(T == "InteractConnectPropWithMoveObject")
		asOutBody += ind + "InteractConnectPropWithMoveObject(" + EscapeAsString(GetParam(aNode, 0)) + ", " + EscapeAsString(GetParam(aNode, 1)) + ", " + EscapeAsString(GetParam(aNode, 2)) + ", " + FormatBoolLiteral(GetParam(aNode, 3), true) + ", " + FormatBoolLiteral(GetParam(aNode, 4), false) + ", " + FormatIntLiteral(GetParam(aNode, 5), "0") + ");\n";
	else if(T == "InteractConnectPropWithRope")
		asOutBody += ind + "InteractConnectPropWithRope(" + EscapeAsString(GetParam(aNode, 0)) + ", " + EscapeAsString(GetParam(aNode, 1)) + ", " + EscapeAsString(GetParam(aNode, 2)) + ", " + FormatBoolLiteral(GetParam(aNode, 3), true) + ", " + FormatFloatLiteral(GetParam(aNode, 4), "1.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 5), "0.5f") + ", " + FormatFloatLiteral(GetParam(aNode, 6), "3.0f") + ", " + FormatBoolLiteral(GetParam(aNode, 7), false) + ", " + FormatIntLiteral(GetParam(aNode, 8), "0") + ");\n";
	else if(T == "RemoveEntityCollideCallback")
		asOutBody += ind + "RemoveEntityCollideCallback(" + EscapeAsString(GetParam(aNode, 0, "Player")) + ", " + EscapeAsString(GetParam(aNode, 1)) + ");\n";
	else if(T == "RemoveUseItemCallback")
		asOutBody += ind + "RemoveUseItemCallback(" + EscapeAsString(GetParam(aNode, 0)) + ");\n";
	else if(T == "RemoveCombineCallback")
		asOutBody += ind + "RemoveCombineCallback(" + EscapeAsString(GetParam(aNode, 0)) + ");\n";
	// ---- ADDITIONAL AUDIO, PARTICLES, LIGHTS, FOG, SKYBOX, VOICES & INSANITY ----
	else if(T == "FadeInSound")
		asOutBody += ind + "FadeInSound(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatFloatLiteral(GetParam(aNode, 1), "2.0f") + ", " + FormatBoolLiteral(GetParam(aNode, 2), false) + ");\n";
	else if(T == "FadeGlobalSoundVolume")
		asOutBody += ind + "FadeGlobalSoundVolume(" + FormatFloatLiteral(GetParam(aNode, 0), "0.3f") + ", " + FormatFloatLiteral(GetParam(aNode, 1), "1.5f") + ");\n";
	else if(T == "FadeGlobalSoundSpeed")
		asOutBody += ind + "FadeGlobalSoundSpeed(" + FormatFloatLiteral(GetParam(aNode, 0), "0.65f") + ", " + FormatFloatLiteral(GetParam(aNode, 1), "1.5f") + ");\n";
	else if(T == "PreloadSound")
		asOutBody += ind + "PreloadSound(" + EscapeAsString(GetParam(aNode, 0)) + ");\n";
	else if(T == "PreloadParticleSystem")
		asOutBody += ind + "PreloadParticleSystem(" + EscapeAsString(GetParam(aNode, 0)) + ");\n";
	else if(T == "DestroyParticleSystem")
		asOutBody += ind + "DestroyParticleSystem(" + EscapeAsString(GetParam(aNode, 0)) + ");\n";
	else if(T == "CreateParticleSystemAtEntityExt")
		asOutBody += ind + "CreateParticleSystemAtEntityExt(" + EscapeAsString(GetParam(aNode, 0)) + ", " + EscapeAsString(GetParam(aNode, 1)) + ", " + EscapeAsString(GetParam(aNode, 2)) + ", " + FormatBoolLiteral(GetParam(aNode, 3), false) + ", "
				  + FormatFloatLiteral(GetParam(aNode, 4), "1.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 5), "1.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 6), "1.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 7), "1.0f") + ", "
				  + FormatBoolLiteral(GetParam(aNode, 8), false) + ", " + FormatFloatLiteral(GetParam(aNode, 9), "1.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 10), "2.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 11), "20.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 12), "25.0f") + ");\n";
	else if(T == "SetLightFlickerActive")
		asOutBody += ind + "SetLightFlickerActive(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatBoolLiteral(GetParam(aNode, 1), true) + ");\n";
	else if(T == "FadeSepiaColorTo")
		asOutBody += ind + "FadeSepiaColorTo(" + FormatFloatLiteral(GetParam(aNode, 0), "0.8f") + ", " + FormatFloatLiteral(GetParam(aNode, 1), "1.0f") + ");\n";
	else if(T == "FadeRadialBlurTo")
		asOutBody += ind + "FadeRadialBlurTo(" + FormatFloatLiteral(GetParam(aNode, 0), "0.08f") + ", " + FormatFloatLiteral(GetParam(aNode, 1), "1.0f") + ");\n";
	else if(T == "SetRadialBlurStartDist")
		asOutBody += ind + "SetRadialBlurStartDist(" + FormatFloatLiteral(GetParam(aNode, 0), "0.3f") + ");\n";
	else if(T == "SetInDarknessEffectsActive")
		asOutBody += ind + "SetInDarknessEffectsActive(" + FormatBoolLiteral(GetParam(aNode, 0), true) + ");\n";
	else if(T == "SetFogActive")
		asOutBody += ind + "SetFogActive(" + FormatBoolLiteral(GetParam(aNode, 0), true) + ");\n";
	else if(T == "SetFogColor")
		asOutBody += ind + "SetFogColor(" + FormatFloatLiteral(GetParam(aNode, 0), "0.08f") + ", " + FormatFloatLiteral(GetParam(aNode, 1), "0.10f") + ", " + FormatFloatLiteral(GetParam(aNode, 2), "0.14f") + ", " + FormatFloatLiteral(GetParam(aNode, 3), "1.0f") + ");\n";
	else if(T == "SetFogProperties")
		asOutBody += ind + "SetFogProperties(" + FormatFloatLiteral(GetParam(aNode, 0), "2.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 1), "24.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 2), "1.0f") + ", " + FormatBoolLiteral(GetParam(aNode, 3), true) + ");\n";
	else if(T == "SetSkyBoxActive")
		asOutBody += ind + "SetSkyBoxActive(" + FormatBoolLiteral(GetParam(aNode, 0), true) + ");\n";
	else if(T == "SetSkyBoxTexture")
		asOutBody += ind + "SetSkyBoxTexture(" + EscapeAsString(GetParam(aNode, 0)) + ");\n";
	else if(T == "SetSkyBoxColor")
		asOutBody += ind + "SetSkyBoxColor(" + FormatFloatLiteral(GetParam(aNode, 0), "1.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 1), "1.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 2), "1.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 3), "1.0f") + ");\n";
	else if(T == "AddEffectVoice")
		asOutBody += ind + "AddEffectVoice(" + EscapeAsString(GetParam(aNode, 0)) + ", " + EscapeAsString(GetParam(aNode, 1)) + ", " + EscapeAsString(GetParam(aNode, 2)) + ", " + EscapeAsString(GetParam(aNode, 3)) + ", "
				  + FormatBoolLiteral(GetParam(aNode, 4), false) + ", " + EscapeAsString(GetParam(aNode, 5)) + ", " + FormatFloatLiteral(GetParam(aNode, 6), "0.0f") + ", " + FormatFloatLiteral(GetParam(aNode, 7), "20.0f") + ");\n";
	else if(T == "StopAllEffectVoices")
		asOutBody += ind + "StopAllEffectVoices(" + FormatFloatLiteral(GetParam(aNode, 0), "0.5f") + ");\n";
	else if(T == "StartInsanityEvent")
		asOutBody += ind + "StartInsanityEvent(" + EscapeAsString(GetParam(aNode, 0)) + ");\n";
	else if(T == "StartRandomInsanityEvent")
		asOutBody += ind + "StartRandomInsanityEvent();\n";
	else if(T == "StopCurrentInsanityEvent")
		asOutBody += ind + "StopCurrentInsanityEvent();\n";
	else if(T == "SetInsanitySetEnabled")
		asOutBody += ind + "SetInsanitySetEnabled(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatBoolLiteral(GetParam(aNode, 1), true) + ");\n";
	// ---- SAVES, CHECKPOINTS, CREDITS, HINTS & LOGS ----
	else if(T == "AutoSave")
		asOutBody += ind + "AutoSave();\n";
	else if(T == "CheckPoint")
	{
		std::vector<int> vRespawn = GetTargetNodesForPin(aNode.mlId, 1);
		tString sCbName;
		if(!vRespawn.empty())
		{
			int lIdx = ++alDelayCounter;
			sCbName = "TH_CheckPoint_" + cString::ToString(lIdx);
			tString sRespBody;
			EmitPinTargets(aNode.mlId, 1, asTab, asTab, sRespBody, asOutExtraFuncs, alDelayCounter, asetVisited);
			asOutExtraFuncs += "\nvoid " + sCbName + "(string &in asName, int alCount)\n{\n" + sRespBody + "}\n";
		}
		asOutBody += ind + "CheckPoint(" + EscapeAsString(GetParam(aNode, 0)) + ", "
				  + EscapeAsString(GetParam(aNode, 1)) + ", "
				  + EscapeAsString(sCbName) + ", "
				  + EscapeAsString(GetParam(aNode, 2)) + ", "
				  + EscapeAsString(GetParam(aNode, 3)) + ");\n";
	}
	else if(T == "SetupLoadScreen")
		asOutBody += ind + "SetupLoadScreen(" + EscapeAsString(GetParam(aNode, 0)) + ", " + EscapeAsString(GetParam(aNode, 1)) + ", " + FormatIntLiteral(GetParam(aNode, 2), "0") + ", " + EscapeAsString(GetParam(aNode, 3)) + ");\n";
	else if(T == "SetMapDisplayNameEntry")
		asOutBody += ind + "SetMapDisplayNameEntry(" + EscapeAsString(GetParam(aNode, 0)) + ");\n";
	else if(T == "ClearSavedMaps")
		asOutBody += ind + "ClearSavedMaps();\n";
	else if(T == "CreateDataCache")
		asOutBody += ind + "CreateDataCache();\n";
	else if(T == "DestroyDataCache")
		asOutBody += ind + "DestroyDataCache();\n";
	else if(T == "StartCredits")
		asOutBody += ind + "StartCredits(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatBoolLiteral(GetParam(aNode, 1), false) + ", " + EscapeAsString(GetParam(aNode, 2)) + ", " + EscapeAsString(GetParam(aNode, 3)) + ", " + FormatIntLiteral(GetParam(aNode, 4), "0") + ");\n";
	else if(T == "AddKeyPart")
		asOutBody += ind + "AddKeyPart(" + FormatIntLiteral(GetParam(aNode, 0), "1") + ");\n";
	else if(T == "StartDemoEnd")
		asOutBody += ind + "StartDemoEnd();\n";
	else if(T == "UnlockAchievement")
		asOutBody += ind + "UnlockAchievement(" + EscapeAsString(GetParam(aNode, 0)) + ");\n";
	else if(T == "ReturnOpenJournal")
		asOutBody += ind + "ReturnOpenJournal(" + FormatBoolLiteral(GetParam(aNode, 0), true) + ");\n";
	else if(T == "SetNumberOfQuestsInMap")
		asOutBody += ind + "SetNumberOfQuestsInMap(" + FormatIntLiteral(GetParam(aNode, 0), "1") + ");\n";
	else if(T == "RemoveHint")
		asOutBody += ind + "RemoveHint(" + EscapeAsString(GetParam(aNode, 0)) + ");\n";
	else if(T == "BlockHint")
		asOutBody += ind + "BlockHint(" + EscapeAsString(GetParam(aNode, 0)) + ");\n";
	else if(T == "UnBlockHint")
		asOutBody += ind + "UnBlockHint(" + EscapeAsString(GetParam(aNode, 0)) + ");\n";
	else if(T == "Print")
		asOutBody += ind + "Print(" + EscapeAsString(GetParam(aNode, 0)) + ");\n";
	else if(T == "ProgLog")
		asOutBody += ind + "ProgLog(" + EscapeAsString(GetParam(aNode, 0, "Medium")) + ", " + EscapeAsString(GetParam(aNode, 1)) + ");\n";
	// ---- TIMERS, VARIABLES & CONDITIONAL BRANCHES ----
	else if(T == "RemoveTimer")
		asOutBody += ind + "RemoveTimer(" + EscapeAsString(GetParam(aNode, 0)) + ");\n";
	else if(T == "SetLocalVarFloat")
		asOutBody += ind + "SetLocalVarFloat(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatFloatLiteral(GetParam(aNode, 1), "1.0f") + ");\n";
	else if(T == "AddLocalVarFloat")
		asOutBody += ind + "AddLocalVarFloat(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatFloatLiteral(GetParam(aNode, 1), "0.5f") + ");\n";
	else if(T == "SetLocalVarString")
		asOutBody += ind + "SetLocalVarString(" + EscapeAsString(GetParam(aNode, 0)) + ", " + EscapeAsString(GetParam(aNode, 1)) + ");\n";
	else if(T == "AddLocalVarString")
		asOutBody += ind + "AddLocalVarString(" + EscapeAsString(GetParam(aNode, 0)) + ", " + EscapeAsString(GetParam(aNode, 1)) + ");\n";
	else if(T == "SetGlobalVarInt")
		asOutBody += ind + "SetGlobalVarInt(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatIntLiteral(GetParam(aNode, 1), "1") + ");\n";
	else if(T == "AddGlobalVarInt")
		asOutBody += ind + "AddGlobalVarInt(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatIntLiteral(GetParam(aNode, 1), "1") + ");\n";
	else if(T == "SetGlobalVarFloat")
		asOutBody += ind + "SetGlobalVarFloat(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatFloatLiteral(GetParam(aNode, 1), "1.0f") + ");\n";
	else if(T == "AddGlobalVarFloat")
		asOutBody += ind + "AddGlobalVarFloat(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatFloatLiteral(GetParam(aNode, 1), "0.5f") + ");\n";
	else if(T == "SetGlobalVarString")
		asOutBody += ind + "SetGlobalVarString(" + EscapeAsString(GetParam(aNode, 0)) + ", " + EscapeAsString(GetParam(aNode, 1)) + ");\n";
	else if(T == "AddGlobalVarString")
		asOutBody += ind + "AddGlobalVarString(" + EscapeAsString(GetParam(aNode, 0)) + ", " + EscapeAsString(GetParam(aNode, 1)) + ");\n";
	else if(T.size() > 2 && T[0] == 'I' && T[1] == 'f')
	{
		auto CleanOp = [](const tString& s, bool bEqOnly = false) -> tString
		{
			if(s == "==" || s == "!=") return s;
			if(!bEqOnly && (s == "<" || s == ">" || s == "<=" || s == ">=")) return s;
			return "==";
		};
		tString sCond;
		if(T == "IfLocalVarFloat")
			sCond = "GetLocalVarFloat(" + EscapeAsString(GetParam(aNode, 0)) + ") " + CleanOp(GetParam(aNode, 1, ">=")) + " " + FormatFloatLiteral(GetParam(aNode, 2), "1.0f");
		else if(T == "IfLocalVarString")
			sCond = "GetLocalVarString(" + EscapeAsString(GetParam(aNode, 0)) + ") " + CleanOp(GetParam(aNode, 1, "=="), true) + " " + EscapeAsString(GetParam(aNode, 2));
		else if(T == "IfGlobalVarInt")
			sCond = "GetGlobalVarInt(" + EscapeAsString(GetParam(aNode, 0)) + ") " + CleanOp(GetParam(aNode, 1, "==")) + " " + FormatIntLiteral(GetParam(aNode, 2), "1");
		else if(T == "IfGlobalVarFloat")
			sCond = "GetGlobalVarFloat(" + EscapeAsString(GetParam(aNode, 0)) + ") " + CleanOp(GetParam(aNode, 1, ">=")) + " " + FormatFloatLiteral(GetParam(aNode, 2), "1.0f");
		else if(T == "IfGlobalVarString")
			sCond = "GetGlobalVarString(" + EscapeAsString(GetParam(aNode, 0)) + ") " + CleanOp(GetParam(aNode, 1, "=="), true) + " " + EscapeAsString(GetParam(aNode, 2));
		else if(T == "IfHasItem")
			sCond = "HasItem(" + EscapeAsString(GetParam(aNode, 0)) + ")";
		else if(T == "IfEntityExists")
			sCond = "GetEntityExists(" + EscapeAsString(GetParam(aNode, 0)) + ")";
		else if(T == "IfEntitiesCollide")
			sCond = "GetEntitiesCollide(" + EscapeAsString(GetParam(aNode, 0, "Player")) + ", " + EscapeAsString(GetParam(aNode, 1)) + ")";
		else if(T == "IfLanternActive")
			sCond = "GetLanternActive()";
		else if(T == "IfPlayerHealth")
			sCond = "GetPlayerHealth() " + CleanOp(GetParam(aNode, 0, "<=")) + " " + FormatFloatLiteral(GetParam(aNode, 1), "50.0f");
		else if(T == "IfPlayerSanity")
			sCond = "GetPlayerSanity() " + CleanOp(GetParam(aNode, 0, "<=")) + " " + FormatFloatLiteral(GetParam(aNode, 1), "50.0f");
		else if(T == "IfPlayerLampOil")
			sCond = "GetPlayerLampOil() " + CleanOp(GetParam(aNode, 0, "<=")) + " " + FormatFloatLiteral(GetParam(aNode, 1), "25.0f");
		else if(T == "IfSwingDoorLocked")
			sCond = "GetSwingDoorLocked(" + EscapeAsString(GetParam(aNode, 0)) + ")";
		else if(T == "IfSwingDoorClosed")
			sCond = "GetSwingDoorClosed(" + EscapeAsString(GetParam(aNode, 0)) + ")";
		else if(T == "IfSwingDoorState")
			sCond = "GetSwingDoorState(" + EscapeAsString(GetParam(aNode, 0)) + ") " + CleanOp(GetParam(aNode, 1, "==")) + " " + FormatIntLiteral(GetParam(aNode, 2), "1");
		else if(T == "IfLeverState")
			sCond = "GetLeverState(" + EscapeAsString(GetParam(aNode, 0)) + ") " + CleanOp(GetParam(aNode, 1, "==")) + " " + FormatIntLiteral(GetParam(aNode, 2), "1");
		else if(T == "IfQuestAdded")
			sCond = "QuestIsAdded(" + EscapeAsString(GetParam(aNode, 0)) + ")";
		else if(T == "IfQuestCompleted")
			sCond = "QuestIsCompleted(" + EscapeAsString(GetParam(aNode, 0)) + ")";
		else if(T == "IfPropInteracted")
			sCond = "GetPropIsInteractedWith(" + EscapeAsString(GetParam(aNode, 0)) + ")";
		else if(T == "IfPropHealth")
			sCond = "GetPropHealth(" + EscapeAsString(GetParam(aNode, 0)) + ") " + CleanOp(GetParam(aNode, 1, "<=")) + " " + FormatFloatLiteral(GetParam(aNode, 2), "50.0f");
		else if(T == "IfEffectVoiceActive")
			sCond = "GetEffectVoiceActive()";
		else if(T == "IfFlashbackActive")
			sCond = "GetFlashbackIsActive()";
		else if(T == "IfEnemyState")
			sCond = "GetEnemyStateName(" + EscapeAsString(GetParam(aNode, 0)) + ") == " + EscapeAsString(GetParam(aNode, 1, "Hunt"));
		else if(T == "IfScriptDebugOn")
			sCond = "ScriptDebugOn()";

		if(!sCond.empty())
		{
			std::vector<int> vTrue  = GetTargetNodesForPin(aNode.mlId, 0);
			std::vector<int> vFalse = GetTargetNodesForPin(aNode.mlId, 1);
			asOutBody += ind + "if(" + sCond + ")\n" + ind + "{\n";
			if(!vTrue.empty())
				EmitPinTargets(aNode.mlId, 0, asIndent + asTab, asTab, asOutBody, asOutExtraFuncs, alDelayCounter, asetVisited);
			asOutBody += ind + "}\n";
			if(!vFalse.empty())
			{
				asOutBody += ind + "else\n" + ind + "{\n";
				EmitPinTargets(aNode.mlId, 1, asIndent + asTab, asTab, asOutBody, asOutExtraFuncs, alDelayCounter, asetVisited);
				asOutBody += ind + "}\n";
			}
			return;
		}
	}
	// ---- ADDITIONAL ENEMIES, NPCS & AMFP ----
	else if(T == "SetEnemyDisabled")
		asOutBody += ind + "SetEnemyDisabled(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatBoolLiteral(GetParam(aNode, 1), true) + ");\n";
	else if(T == "SetEnemyIsHallucination")
		asOutBody += ind + "SetEnemyIsHallucination(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatBoolLiteral(GetParam(aNode, 1), true) + ");\n";
	else if(T == "SetEnemySanityDecreaseActive")
		asOutBody += ind + "SetEnemySanityDecreaseActive(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatBoolLiteral(GetParam(aNode, 1), true) + ");\n";
	else if(T == "TeleportEnemyToNode")
		asOutBody += ind + "TeleportEnemyToNode(" + EscapeAsString(GetParam(aNode, 0)) + ", " + EscapeAsString(GetParam(aNode, 1)) + ", " + FormatBoolLiteral(GetParam(aNode, 2), true) + ");\n";
	else if(T == "TeleportEnemyToEntity")
		asOutBody += ind + "TeleportEnemyToEntity(" + EscapeAsString(GetParam(aNode, 0)) + ", " + EscapeAsString(GetParam(aNode, 1)) + ", " + EscapeAsString(GetParam(aNode, 2)) + ", " + FormatBoolLiteral(GetParam(aNode, 3), true) + ");\n";
	else if(T == "SetNPCAwake")
		asOutBody += ind + "SetNPCAwake(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatBoolLiteral(GetParam(aNode, 1), true) + ", " + FormatBoolLiteral(GetParam(aNode, 2), true) + ");\n";
	else if(T == "SetNPCFollowPlayer")
		asOutBody += ind + "SetNPCFollowPlayer(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatBoolLiteral(GetParam(aNode, 1), true) + ");\n";
	else if(T == "ChangeManPigPose")
		asOutBody += ind + "ChangeManPigPose(" + EscapeAsString(GetParam(aNode, 0)) + ", " + EscapeAsString(GetParam(aNode, 1, "Biped")) + ");\n";
	else if(T == "SetTeslaPigFadeDisabled")
		asOutBody += ind + "SetTeslaPigFadeDisabled(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatBoolLiteral(GetParam(aNode, 1), true) + ");\n";
	else if(T == "SetTeslaPigSoundDisabled")
		asOutBody += ind + "SetTeslaPigSoundDisabled(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatBoolLiteral(GetParam(aNode, 1), true) + ");\n";
	else if(T == "SetTeslaPigEasyEscapeDisabled")
		asOutBody += ind + "SetTeslaPigEasyEscapeDisabled(" + EscapeAsString(GetParam(aNode, 0)) + ", " + FormatBoolLiteral(GetParam(aNode, 1), true) + ");\n";
	else if(T == "ForceTeslaPigSighting")
		asOutBody += ind + "ForceTeslaPigSighting(" + EscapeAsString(GetParam(aNode, 0)) + ");\n";

	// Follow all outgoing fan-out links on pin 0 (top-to-bottom visual order)
	EmitPinTargets(aNode.mlId, 0, asIndent, asTab, asOutBody, asOutExtraFuncs, alDelayCounter, asetVisited);
}

void cScriptNodeGraph::EmitPinTargets(int alFromNodeId, int alFromPinIdx, const tString& asIndent, const tString& asTab,
									  tString& asOutBody, tString& asOutExtraFuncs,
									  int& alDelayCounter, const std::set<int>& asetVisited) const
{
	std::vector<int> vTargets = GetTargetNodesForPin(alFromNodeId, alFromPinIdx);
	for(size_t i = 0; i < vTargets.size(); ++i)
	{
		std::set<int> setBranchVisited = asetVisited;
		EmitChain(vTargets[i], asIndent, asTab, asOutBody, asOutExtraFuncs, alDelayCounter, setBranchVisited);
	}
}

void cScriptNodeGraph::EmitChain(int alStartNodeId, const tString& asIndent, const tString& asTab,
								 tString& asOutBody, tString& asOutExtraFuncs,
								 int& alDelayCounter, std::set<int>& asetVisited) const
{
	if(alStartNodeId < 0) return;
	if(asetVisited.count(alStartNodeId) > 0) return; // Cycle guard

	const cScriptNode* pNode = FindNode(alStartNodeId);
	if(pNode == NULL) return;
	const cScriptNodeDef* pDef = FindNodeDef(pNode->msTypeId);
	if(pDef == NULL) return;

	asetVisited.insert(alStartNodeId);
	EmitSingleAction(*pNode, *pDef, asIndent, asTab, asOutBody, asOutExtraFuncs, alDelayCounter, asetVisited);
}

tString cScriptNodeGraph::PreviewNodeCode(int alNodeId) const
{
	const cScriptNode* pNode = FindNode(alNodeId);
	if(pNode == NULL) return "";
	const cScriptNodeDef* pDef = FindNodeDef(pNode->msTypeId);
	if(pDef == NULL) return "";

	if(pDef->mbIsEvent)
	{
		const tString& T = pNode->msTypeId;
		if(T == "OnStart") return "void OnStart() { ... }";
		if(T == "OnEnter") return "void OnEnter() { ... }";
		if(T == "OnLeave") return "void OnLeave() { ... }";
		if(T == "OnPlayerCollide")
			return "AddEntityCollideCallback(\"Player\", " + EscapeAsString(GetParam(*pNode, 0)) + ", ...);";
		if(T == "OnEntityCollide")
			return "AddEntityCollideCallback(" + EscapeAsString(GetParam(*pNode, 0)) + ", " + EscapeAsString(GetParam(*pNode, 1)) + ", ...);";
		if(T == "OnUseItem")
			return "AddUseItemCallback(\"\", " + EscapeAsString(GetParam(*pNode, 0)) + ", " + EscapeAsString(GetParam(*pNode, 1)) + ", ...);";
		if(T == "OnInteract")
			return "SetEntityPlayerInteractCallback(" + EscapeAsString(GetParam(*pNode, 0)) + ", ...);";
		if(T == "OnPickup")
			return "SetEntityCallbackFunc(" + EscapeAsString(GetParam(*pNode, 0)) + ", \"TH_Pickup_...\");";
		if(T == "OnLookAt")
			return "SetEntityPlayerLookAtCallback(" + EscapeAsString(GetParam(*pNode, 0)) + ", ...);";
		if(T == "OnConnectionState")
			return "SetEntityConnectionStateChangeCallback(" + EscapeAsString(GetParam(*pNode, 0)) + ", ...);";
		if(T == "OnTimer")
			return "void " + GetParam(*pNode, 0, "OnMyTimer") + "(string &in asTimer) { ... }";
		if(T == "OnCombineItems")
			return "AddCombineCallback(\"\", " + EscapeAsString(GetParam(*pNode, 0)) + ", " + EscapeAsString(GetParam(*pNode, 1)) + ", ...);";
		if(T == "OnLanternLit")
			return "SetLanternLitCallback(\"TH_LanternLit_...\");";
		if(T == "OnEffectVoiceOver")
			return "SetEffectVoiceOverCallback(\"TH_VoiceOver_...\");";
		if(T == "OnMultiSliderState")
			return "SetMultiSliderCallback(" + EscapeAsString(GetParam(*pNode, 0)) + ", ...);";
		if(T == "StickyNote")
			return "// Visual Sticky Note (comment only)";
		return "";
	}

	if(pNode->msTypeId == "Reroute")
		return "// Wire Reroute Dot (transparent pass-through)";

	// Action preview (single node only — suppress downstream traversal using dummy visited set containing all other nodes)
	tString sBody, sExtra;
	int lDelay = 0;
	std::set<int> setOnlyThis;
	for(size_t i = 0; i < mvNodes.size(); ++i)
		if(mvNodes[i].mlId != alNodeId) setOnlyThis.insert(mvNodes[i].mlId);
	EmitSingleAction(*pNode, *pDef, "", "    ", sBody, sExtra, lDelay, setOnlyThis);
	while(!sBody.empty() && (sBody[sBody.size() - 1] == '\n' || sBody[sBody.size() - 1] == '\r'))
		sBody.erase(sBody.size() - 1);
	return sBody;
}

tString cScriptNodeGraph::PreviewChainCode(int alNodeId) const
{
	const cScriptNode* pNode = FindNode(alNodeId);
	if(pNode == NULL) return "";
	const cScriptNodeDef* pDef = FindNodeDef(pNode->msTypeId);
	if(pDef == NULL) return "";

	if(!pDef->mbIsEvent)
		return PreviewNodeCode(alNodeId);

	if(pNode->msTypeId == "StickyNote")
		return "// Visual Sticky Note (comment only)";

	tString sBody, sExtra;
	int lDelay = 0;
	std::set<int> setVisited;
	setVisited.insert(alNodeId);
	EmitPinTargets(alNodeId, 0, "  ", "  ", sBody, sExtra, lDelay, setVisited);

	tString sHead = PreviewNodeCode(alNodeId);
	if(sBody.empty())
		return sHead + "\n// (No connected actions yet)";

	tString sOut = sHead + "\n" + sBody;
	if(!sExtra.empty())
		sOut += sExtra;
	while(!sOut.empty() && (sOut[sOut.size() - 1] == '\n' || sOut[sOut.size() - 1] == '\r'))
		sOut.erase(sOut.size() - 1);
	return sOut;
}

tString cScriptNodeGraph::GetNodeCodeSearchNeedle(int alNodeId) const
{
	const cScriptNode* pNode = FindNode(alNodeId);
	if(pNode == NULL) return "";
	const cScriptNodeDef* pDef = FindNodeDef(pNode->msTypeId);
	if(pDef == NULL) return "";

	const tString& T = pNode->msTypeId;
	if(T == "StickyNote" || T == "Reroute") return "";

	if(pDef->mbIsEvent)
	{
		if(T == "OnStart") return "void OnStart()";
		if(T == "OnEnter") return "void OnEnter()";
		if(T == "OnLeave") return "void OnLeave()";
		if(T == "OnPlayerCollide")
			return "AddEntityCollideCallback(\"Player\", " + EscapeAsString(GetParam(*pNode, 0));
		if(T == "OnEntityCollide")
			return "AddEntityCollideCallback(" + EscapeAsString(GetParam(*pNode, 0)) + ", " + EscapeAsString(GetParam(*pNode, 1));
		if(T == "OnUseItem")
			return "AddUseItemCallback(\"\", " + EscapeAsString(GetParam(*pNode, 0)) + ", " + EscapeAsString(GetParam(*pNode, 1));
		if(T == "OnInteract")
			return "SetEntityPlayerInteractCallback(" + EscapeAsString(GetParam(*pNode, 0));
		if(T == "OnPickup")
			return "SetEntityCallbackFunc(" + EscapeAsString(GetParam(*pNode, 0));
		if(T == "OnLookAt")
			return "SetEntityPlayerLookAtCallback(" + EscapeAsString(GetParam(*pNode, 0));
		if(T == "OnConnectionState")
			return "SetEntityConnectionStateChangeCallback(" + EscapeAsString(GetParam(*pNode, 0));
		if(T == "OnCombineItems")
			return "AddCombineCallback(\"\", " + EscapeAsString(GetParam(*pNode, 0)) + ", " + EscapeAsString(GetParam(*pNode, 1));
		if(T == "OnLanternLit")
			return "SetLanternLitCallback(";
		if(T == "OnEffectVoiceOver")
			return "SetEffectVoiceOverCallback(";
		if(T == "OnMultiSliderState")
			return "SetMultiSliderCallback(" + EscapeAsString(GetParam(*pNode, 0));
		if(T == "OnTimer")
		{
			tString sFunc = GetParam(*pNode, 0, "OnMyTimer");
			tString sClean;
			for(size_t c = 0; c < sFunc.size(); ++c)
			{
				char ch = sFunc[c];
				if((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_')
					sClean.push_back(ch);
			}
			if(sClean.empty() || (sClean[0] >= '0' && sClean[0] <= '9'))
				return "(string &in asTimer)";
			return "void " + sClean + "(string &in asTimer)";
		}
		return "";
	}
	if(T == "Delay")
		return "AddTimer(\"th_delay_";

	// For action nodes, skip any injected Debug Trace line so we jump straight to the action call itself
	tString sCode = PreviewNodeCode(alNodeId);
	size_t lPos = 0;
	while(lPos < sCode.size())
	{
		size_t lNL = sCode.find('\n', lPos);
		tString sLine = (lNL == tString::npos) ? sCode.substr(lPos) : sCode.substr(lPos, lNL - lPos);
		if(!sLine.empty() && sLine.find("AddDebugMessage(\"[Node #") == tString::npos)
			return sLine;
		if(lNL == tString::npos) break;
		lPos = lNL + 1;
	}
	return sCode;
}

tString cScriptNodeGraph::CompileToHps(int alTabSpaces, bool abEmbedMetadata) const
{
	tString sTab(alTabSpaces == 2 ? 2 : 4, ' ');
	tString sStartRegs;
	tString sStartBody;
	tString sEnterBody;
	tString sLeaveBody;
	tString sCallbacks;
	int lDelayCounter = 0;
	int lCbCounter = 0;
	std::set<tString> setUsedTimerFuncs;

	for(size_t i = 0; i < mvNodes.size(); ++i)
	{
		const cScriptNode& node = mvNodes[i];
		const cScriptNodeDef* pDef = FindNodeDef(node.msTypeId);
		if(pDef == NULL || !pDef->mbIsEvent) continue;

		std::set<int> setVisited;
		setVisited.insert(node.mlId);

		auto MakeEventTrace = [&](const tString& asInd) -> tString
		{
			if(!mbDebugTraceEnabled || node.msTypeId == "StickyNote") return "";
			tString sTag = "[Event #" + cString::ToString(node.mlId) + "] " + pDef->msTitle;
			if(!node.mvParamValues.empty() && !node.mvParamValues[0].empty())
				sTag += " (" + node.mvParamValues[0] + ")";
			return asInd + "AddDebugMessage(" + EscapeAsString(sTag) + ", false);\n";
		};

		if(node.msTypeId == "OnStart")
		{
			sStartBody += MakeEventTrace(sTab);
			EmitPinTargets(node.mlId, 0, sTab, sTab, sStartBody, sCallbacks, lDelayCounter, setVisited);
		}
		else if(node.msTypeId == "OnEnter")
		{
			sEnterBody += MakeEventTrace(sTab);
			EmitPinTargets(node.mlId, 0, sTab, sTab, sEnterBody, sCallbacks, lDelayCounter, setVisited);
		}
		else if(node.msTypeId == "OnLeave")
		{
			sLeaveBody += MakeEventTrace(sTab);
			EmitPinTargets(node.mlId, 0, sTab, sTab, sLeaveBody, sCallbacks, lDelayCounter, setVisited);
		}
		else if(node.msTypeId == "OnPlayerCollide")
		{
			tString sFunc = "TH_Collide_" + cString::ToString(++lCbCounter);
			sStartRegs += sTab + "AddEntityCollideCallback(\"Player\", "
					   + EscapeAsString(GetParam(node, 0)) + ", "
					   + EscapeAsString(sFunc) + ", "
					   + FormatBoolLiteral(GetParam(node, 1), true) + ", "
					   + FormatIntLiteral(GetParam(node, 2), "1") + ");\n";

			tString sBody = MakeEventTrace(sTab);
			EmitPinTargets(node.mlId, 0, sTab, sTab, sBody, sCallbacks, lDelayCounter, setVisited);
			sCallbacks += "\nvoid " + sFunc + "(string &in asParent, string &in asChild, int alState)\n{\n" + sBody + "}\n";
		}
		else if(node.msTypeId == "OnEntityCollide")
		{
			tString sFunc = "TH_EntCollide_" + cString::ToString(++lCbCounter);
			sStartRegs += sTab + "AddEntityCollideCallback("
					   + EscapeAsString(GetParam(node, 0)) + ", "
					   + EscapeAsString(GetParam(node, 1)) + ", "
					   + EscapeAsString(sFunc) + ", "
					   + FormatBoolLiteral(GetParam(node, 2), true) + ", "
					   + FormatIntLiteral(GetParam(node, 3), "1") + ");\n";

			tString sBody = MakeEventTrace(sTab);
			EmitPinTargets(node.mlId, 0, sTab, sTab, sBody, sCallbacks, lDelayCounter, setVisited);
			sCallbacks += "\nvoid " + sFunc + "(string &in asParent, string &in asChild, int alState)\n{\n" + sBody + "}\n";
		}
		else if(node.msTypeId == "OnUseItem")
		{
			tString sFunc = "TH_UseItem_" + cString::ToString(++lCbCounter);
			sStartRegs += sTab + "AddUseItemCallback(\"\", "
					   + EscapeAsString(GetParam(node, 0)) + ", "
					   + EscapeAsString(GetParam(node, 1)) + ", "
					   + EscapeAsString(sFunc) + ", "
					   + FormatBoolLiteral(GetParam(node, 2), true) + ");\n";

			tString sBody = MakeEventTrace(sTab);
			EmitPinTargets(node.mlId, 0, sTab, sTab, sBody, sCallbacks, lDelayCounter, setVisited);
			sCallbacks += "\nvoid " + sFunc + "(string &in asItem, string &in asEntity)\n{\n" + sBody + "}\n";
		}
		else if(node.msTypeId == "OnInteract")
		{
			tString sFunc = "TH_Interact_" + cString::ToString(++lCbCounter);
			sStartRegs += sTab + "SetEntityPlayerInteractCallback("
					   + EscapeAsString(GetParam(node, 0)) + ", "
					   + EscapeAsString(sFunc) + ", "
					   + FormatBoolLiteral(GetParam(node, 1), false) + ");\n";

			tString sBody = MakeEventTrace(sTab);
			EmitPinTargets(node.mlId, 0, sTab, sTab, sBody, sCallbacks, lDelayCounter, setVisited);
			sCallbacks += "\nvoid " + sFunc + "(string &in asEntity)\n{\n" + sBody + "}\n";
		}
		else if(node.msTypeId == "OnPickup")
		{
			tString sFunc = "TH_Pickup_" + cString::ToString(++lCbCounter);
			sStartRegs += sTab + "SetEntityCallbackFunc("
					   + EscapeAsString(GetParam(node, 0)) + ", "
					   + EscapeAsString(sFunc) + ");\n";

			tString sBody = MakeEventTrace(sTab + sTab);
			EmitPinTargets(node.mlId, 0, sTab + sTab, sTab, sBody, sCallbacks, lDelayCounter, setVisited);
			sCallbacks += "\nvoid " + sFunc + "(string &in asEntity, string &in asType)\n{\n"
					   + sTab + "if(asType == \"OnPickup\")\n"
					   + sTab + "{\n" + sBody + sTab + "}\n}\n";
		}
		else if(node.msTypeId == "OnLookAt")
		{
			tString sFunc = "TH_LookAt_" + cString::ToString(++lCbCounter);
			sStartRegs += sTab + "SetEntityPlayerLookAtCallback("
					   + EscapeAsString(GetParam(node, 0)) + ", "
					   + EscapeAsString(sFunc) + ", "
					   + FormatBoolLiteral(GetParam(node, 1), true) + ");\n";

			tString sBody = MakeEventTrace(sTab + sTab);
			EmitPinTargets(node.mlId, 0, sTab + sTab, sTab, sBody, sCallbacks, lDelayCounter, setVisited);
			sCallbacks += "\nvoid " + sFunc + "(string &in asEntity, int alState)\n{\n"
					   + sTab + "if(alState == 1)\n"
					   + sTab + "{\n" + sBody + sTab + "}\n}\n";
		}
		else if(node.msTypeId == "OnConnectionState")
		{
			tString sFunc = "TH_Lever_" + cString::ToString(++lCbCounter);
			sStartRegs += sTab + "SetEntityConnectionStateChangeCallback("
					   + EscapeAsString(GetParam(node, 0)) + ", "
					   + EscapeAsString(sFunc) + ");\n";

			tString sStateStr = FormatIntLiteral(GetParam(node, 1), "1");
			tString sBody;
			if(sStateStr == "0")
			{
				sBody = MakeEventTrace(sTab);
				EmitPinTargets(node.mlId, 0, sTab, sTab, sBody, sCallbacks, lDelayCounter, setVisited);
				sCallbacks += "\nvoid " + sFunc + "(string &in asEntity, int alState)\n{\n" + sBody + "}\n";
			}
			else
			{
				sBody = MakeEventTrace(sTab + sTab);
				EmitPinTargets(node.mlId, 0, sTab + sTab, sTab, sBody, sCallbacks, lDelayCounter, setVisited);
				sCallbacks += "\nvoid " + sFunc + "(string &in asEntity, int alState)\n{\n"
						   + sTab + "if(alState == " + sStateStr + ")\n"
						   + sTab + "{\n" + sBody + sTab + "}\n}\n";
			}
		}
		else if(node.msTypeId == "OnTimer")
		{
			tString sFunc = GetParam(node, 0, "OnMyTimer");
			// Sanitize identifier
			tString sClean;
			for(size_t c = 0; c < sFunc.size(); ++c)
			{
				char ch = sFunc[c];
				if((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_')
					sClean.push_back(ch);
			}
			if(sClean.empty() || (sClean[0] >= '0' && sClean[0] <= '9'))
				sClean = "OnTimer_" + cString::ToString(++lCbCounter);
			if(setUsedTimerFuncs.count(sClean) > 0)
			{
				tString sBase = sClean;
				int lDup = 2;
				do { sClean = sBase + "_" + cString::ToString(lDup++); } while(setUsedTimerFuncs.count(sClean) > 0);
			}
			setUsedTimerFuncs.insert(sClean);

			tString sBody = MakeEventTrace(sTab);
			EmitPinTargets(node.mlId, 0, sTab, sTab, sBody, sCallbacks, lDelayCounter, setVisited);
			sCallbacks += "\nvoid " + sClean + "(string &in asTimer)\n{\n" + sBody + "}\n";
		}
		else if(node.msTypeId == "OnCombineItems")
		{
			tString sFunc = "TH_Combine_" + cString::ToString(++lCbCounter);
			sStartRegs += sTab + "AddCombineCallback(\"\", "
					   + EscapeAsString(GetParam(node, 0)) + ", "
					   + EscapeAsString(GetParam(node, 1)) + ", "
					   + EscapeAsString(sFunc) + ", "
					   + FormatBoolLiteral(GetParam(node, 2), true) + ");\n";

			tString sBody = MakeEventTrace(sTab);
			EmitPinTargets(node.mlId, 0, sTab, sTab, sBody, sCallbacks, lDelayCounter, setVisited);
			sCallbacks += "\nvoid " + sFunc + "(string &in asItemA, string &in asItemB)\n{\n" + sBody + "}\n";
		}
		else if(node.msTypeId == "OnLanternLit")
		{
			tString sFunc = "TH_LanternLit_" + cString::ToString(++lCbCounter);
			sStartRegs += sTab + "SetLanternLitCallback(" + EscapeAsString(sFunc) + ");\n";

			tString sLitBody   = MakeEventTrace(sTab + sTab);
			tString sUnlitBody = MakeEventTrace(sTab + sTab);
			EmitPinTargets(node.mlId, 0, sTab + sTab, sTab, sLitBody, sCallbacks, lDelayCounter, setVisited);
			EmitPinTargets(node.mlId, 1, sTab + sTab, sTab, sUnlitBody, sCallbacks, lDelayCounter, setVisited);
			sCallbacks += "\nvoid " + sFunc + "(bool abLit)\n{\n"
					   + sTab + "if(abLit)\n" + sTab + "{\n" + sLitBody + sTab + "}\n"
					   + sTab + "else\n" + sTab + "{\n" + sUnlitBody + sTab + "}\n}\n";
		}
		else if(node.msTypeId == "OnEffectVoiceOver")
		{
			tString sFunc = "TH_VoiceOver_" + cString::ToString(++lCbCounter);
			sStartRegs += sTab + "SetEffectVoiceOverCallback(" + EscapeAsString(sFunc) + ");\n";

			tString sBody = MakeEventTrace(sTab);
			EmitPinTargets(node.mlId, 0, sTab, sTab, sBody, sCallbacks, lDelayCounter, setVisited);
			sCallbacks += "\nvoid " + sFunc + "()\n{\n" + sBody + "}\n";
		}
		else if(node.msTypeId == "OnMultiSliderState")
		{
			tString sFunc = "TH_MultiSlider_" + cString::ToString(++lCbCounter);
			sStartRegs += sTab + "SetMultiSliderCallback(" + EscapeAsString(GetParam(node, 0)) + ", " + EscapeAsString(sFunc) + ");\n";

			int lTarget = cString::ToInt(GetParam(node, 1, "-99").c_str(), -99);
			if(lTarget == -99)
			{
				tString sBody = MakeEventTrace(sTab);
				EmitPinTargets(node.mlId, 0, sTab, sTab, sBody, sCallbacks, lDelayCounter, setVisited);
				sCallbacks += "\nvoid " + sFunc + "(string &in asEntity, int alState)\n{\n" + sBody + "}\n";
			}
			else
			{
				tString sBody = MakeEventTrace(sTab + sTab);
				EmitPinTargets(node.mlId, 0, sTab + sTab, sTab, sBody, sCallbacks, lDelayCounter, setVisited);
				sCallbacks += "\nvoid " + sFunc + "(string &in asEntity, int alState)\n{\n"
						   + sTab + "if(alState == " + cString::ToString(lTarget) + ")\n"
						   + sTab + "{\n" + sBody + sTab + "}\n}\n";
			}
		}
	}

	tString sOut;
	sOut += "// Generated by HPL2 Toolhub Visual Node Script Editor\n\n";
	sOut += "void OnStart()\n{\n";
	if(!sStartRegs.empty()) sOut += sStartRegs;
	if(!sStartRegs.empty() && !sStartBody.empty()) sOut += "\n";
	if(!sStartBody.empty()) sOut += sStartBody;
	sOut += "}\n\n";

	sOut += "void OnEnter()\n{\n";
	if(!sEnterBody.empty()) sOut += sEnterBody;
	sOut += "}\n\n";

	sOut += "void OnLeave()\n{\n";
	if(!sLeaveBody.empty()) sOut += sLeaveBody;
	sOut += "}\n";

	if(!sCallbacks.empty())
		sOut += sCallbacks;

	if(abEmbedMetadata && (!IsEmpty() || mbDebugTraceEnabled))
		sOut += "\n" + SerializeMetadataBlock() + "\n";

	return sOut;
}

namespace
{
	static void StripLineWithExactTrim(tString& asDoc, const tString& asExact)
	{
		size_t lPos = 0;
		while(lPos < asDoc.size())
		{
			size_t lNl = asDoc.find('\n', lPos);
			size_t lLineEnd = (lNl == tString::npos) ? asDoc.size() : lNl;
			tString sLine = asDoc.substr(lPos, lLineEnd - lPos);
			size_t lA = 0, lB = sLine.size();
			while(lA < lB && (sLine[lA] == ' ' || sLine[lA] == '\t' || sLine[lA] == '\r')) ++lA;
			while(lB > lA && (sLine[lB - 1] == ' ' || sLine[lB - 1] == '\t' || sLine[lB - 1] == '\r')) --lB;
			if(sLine.substr(lA, lB - lA) == asExact)
			{
				size_t lEraseEnd = (lNl == tString::npos) ? asDoc.size() : (lNl + 1);
				asDoc.erase(lPos, lEraseEnd - lPos);
				continue;
			}
			if(lNl == tString::npos) break;
			lPos = lNl + 1;
		}
	}

	static size_t FindLifecycleFuncOpenBrace(const tString& asDoc, const char* apFuncName)
	{
		const size_t lNameLen = strlen(apFuncName);
		const size_t lN = asDoc.size();
		int lDepth = 0;
		bool bInLineComment = false;
		bool bInBlockComment = false;
		bool bInString = false;

		auto IsIdentChar = [](char c) -> bool {
			return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
		};

		for(size_t i = 0; i < lN; ++i)
		{
			char c = asDoc[i];
			char nxt = (i + 1 < lN) ? asDoc[i + 1] : '\0';

			if(bInLineComment)
			{
				if(c == '\n') bInLineComment = false;
				continue;
			}
			if(bInBlockComment)
			{
				if(c == '*' && nxt == '/') { bInBlockComment = false; ++i; }
				continue;
			}
			if(bInString)
			{
				if(c == '\\' && i + 1 < lN) { ++i; continue; }
				if(c == '"') bInString = false;
				continue;
			}

			if(c == '/' && nxt == '/') { bInLineComment = true; ++i; continue; }
			if(c == '/' && nxt == '*') { bInBlockComment = true; ++i; continue; }
			if(c == '"') { bInString = true; continue; }

			if(c == '{') { ++lDepth; continue; }
			if(c == '}') { if(lDepth > 0) --lDepth; continue; }

			if(lDepth == 0 && c == 'v' && i + 4 < lN && asDoc.compare(i, 4, "void") == 0 &&
			   (i == 0 || !IsIdentChar(asDoc[i - 1])) && !IsIdentChar(asDoc[i + 4]))
			{
				size_t p = i + 4;
				while(p < lN && (asDoc[p] == ' ' || asDoc[p] == '\t' || asDoc[p] == '\r' || asDoc[p] == '\n')) ++p;
				if(p + lNameLen <= lN && asDoc.compare(p, lNameLen, apFuncName) == 0 &&
				   (p + lNameLen == lN || !IsIdentChar(asDoc[p + lNameLen])))
				{
					p += lNameLen;
					while(p < lN && (asDoc[p] == ' ' || asDoc[p] == '\t' || asDoc[p] == '\r' || asDoc[p] == '\n')) ++p;
					if(p < lN && asDoc[p] == '(')
					{
						++p;
						while(p < lN && (asDoc[p] == ' ' || asDoc[p] == '\t' || asDoc[p] == '\r' || asDoc[p] == '\n')) ++p;
						if(p < lN && asDoc[p] == ')')
						{
							++p;
							while(p < lN && (asDoc[p] == ' ' || asDoc[p] == '\t' || asDoc[p] == '\r' || asDoc[p] == '\n')) ++p;
							if(p < lN && asDoc[p] == '{')
								return p;
						}
					}
				}
			}
		}
		return tString::npos;
	}

	static size_t FindMatchingCloseBrace(const tString& asDoc, size_t alOpenBrace)
	{
		if(alOpenBrace == tString::npos || alOpenBrace >= asDoc.size() || asDoc[alOpenBrace] != '{')
			return tString::npos;
		const size_t lN = asDoc.size();
		int lDepth = 0;
		bool bInLineComment = false;
		bool bInBlockComment = false;
		bool bInString = false;

		for(size_t i = alOpenBrace; i < lN; ++i)
		{
			char c = asDoc[i];
			char nxt = (i + 1 < lN) ? asDoc[i + 1] : '\0';
			if(bInLineComment) { if(c == '\n') bInLineComment = false; continue; }
			if(bInBlockComment) { if(c == '*' && nxt == '/') { bInBlockComment = false; ++i; } continue; }
			if(bInString) { if(c == '\\' && i + 1 < lN) { ++i; continue; } if(c == '"') bInString = false; continue; }
			if(c == '/' && nxt == '/') { bInLineComment = true; ++i; continue; }
			if(c == '/' && nxt == '*') { bInBlockComment = true; ++i; continue; }
			if(c == '"') { bInString = true; continue; }
			if(c == '{') ++lDepth;
			else if(c == '}')
			{
				--lDepth;
				if(lDepth == 0) return i;
			}
		}
		return tString::npos;
	}

	static void StripLegacyTopLevelFuncByPrefix(tString& asDoc, const tString& asSigPrefix)
	{
		size_t lSearch = 0;
		while(lSearch < asDoc.size())
		{
			size_t lPos = asDoc.find(asSigPrefix, lSearch);
			if(lPos == tString::npos) break;

			// Ensure it is at start of a line (optional leading spaces/tabs)
			size_t lLineStart = lPos;
			bool bCleanStart = true;
			while(lLineStart > 0 && asDoc[lLineStart - 1] != '\n')
			{
				--lLineStart;
				if(asDoc[lLineStart] != ' ' && asDoc[lLineStart] != '\t' && asDoc[lLineStart] != '\r')
				{
					bCleanStart = false;
					break;
				}
			}
			if(!bCleanStart) { lSearch = lPos + asSigPrefix.size(); continue; }

			size_t lOpenBrace = asDoc.find('{', lPos + asSigPrefix.size());
			size_t lCloseBrace = FindMatchingCloseBrace(asDoc, lOpenBrace);
			if(lCloseBrace == tString::npos) { lSearch = lPos + asSigPrefix.size(); continue; }

			size_t lEraseEnd = lCloseBrace + 1;
			while(lEraseEnd < asDoc.size() && (asDoc[lEraseEnd] == ' ' || asDoc[lEraseEnd] == '\t' || asDoc[lEraseEnd] == '\r'))
				++lEraseEnd;
			if(lEraseEnd < asDoc.size() && asDoc[lEraseEnd] == '\n') ++lEraseEnd;
			if(lLineStart > 0 && asDoc[lLineStart - 1] == '\n') --lLineStart;

			asDoc.erase(lLineStart, lEraseEnd - lLineStart);
			lSearch = lLineStart;
		}
	}

	static void StripLegacyLinesInLifecycleFunc(tString& asDoc, const char* apFuncName, const std::set<tString>& asetTrimmedLines)
	{
		if(asetTrimmedLines.empty()) return;
		size_t lOpen = FindLifecycleFuncOpenBrace(asDoc, apFuncName);
		size_t lClose = FindMatchingCloseBrace(asDoc, lOpen);
		if(lOpen == tString::npos || lClose == tString::npos || lClose <= lOpen + 1) return;

		tString sBody = asDoc.substr(lOpen + 1, lClose - (lOpen + 1));
		tString sNewBody;
		size_t lPos = 0;
		while(lPos < sBody.size())
		{
			size_t lNl = sBody.find('\n', lPos);
			size_t lLineEnd = (lNl == tString::npos) ? sBody.size() : lNl;
			tString sLine = sBody.substr(lPos, lLineEnd - lPos);
			size_t lA = 0, lB = sLine.size();
			while(lA < lB && (sLine[lA] == ' ' || sLine[lA] == '\t' || sLine[lA] == '\r')) ++lA;
			while(lB > lA && (sLine[lB - 1] == ' ' || sLine[lB - 1] == '\t' || sLine[lB - 1] == '\r')) --lB;
			tString sTrim = sLine.substr(lA, lB - lA);

			bool bRemove = (!sTrim.empty() && asetTrimmedLines.count(sTrim) > 0);
			if(!bRemove)
			{
				sNewBody += sLine;
				if(lNl != tString::npos) sNewBody += "\n";
			}
			if(lNl == tString::npos) break;
			lPos = lNl + 1;
		}
		asDoc.replace(lOpen + 1, lClose - (lOpen + 1), sNewBody);
	}

	static bool BodyContainsUncommentedCall(const tString& asBody, const char* apHookCall)
	{
		size_t lPos = 0;
		bool bInBlock = false;
		while(lPos < asBody.size())
		{
			size_t lNl = asBody.find('\n', lPos);
			tString sLn = (lNl == tString::npos) ? asBody.substr(lPos) : asBody.substr(lPos, lNl - lPos);
			tString sCode;
			for(size_t i = 0; i < sLn.size(); ++i)
			{
				char c = sLn[i];
				char nxt = (i + 1 < sLn.size()) ? sLn[i + 1] : '\0';
				if(bInBlock)
				{
					if(c == '*' && nxt == '/') { bInBlock = false; ++i; }
					continue;
				}
				if(c == '/' && nxt == '/') break;
				if(c == '/' && nxt == '*') { bInBlock = true; ++i; continue; }
				sCode.push_back(c);
			}
			if(sCode.find(apHookCall) != tString::npos)
				return true;
			if(lNl == tString::npos) break;
			lPos = lNl + 1;
		}
		return false;
	}

	static void EnsureLifecycleHook(tString& asDoc, const char* apFuncName, const char* apHookCall,
									const tString& asIndent, bool abNeedHook)
	{
		if(!abNeedHook)
		{
			StripLineWithExactTrim(asDoc, apHookCall);
			return;
		}

		size_t lBrace = FindLifecycleFuncOpenBrace(asDoc, apFuncName);
		if(lBrace != tString::npos)
		{
			size_t lClose = FindMatchingCloseBrace(asDoc, lBrace);
			if(lClose != tString::npos && lClose > lBrace + 1)
			{
				tString sBody = asDoc.substr(lBrace + 1, lClose - (lBrace + 1));
				if(BodyContainsUncommentedCall(sBody, apHookCall))
					return;
			}
			bool bNeedsTrailingNl = (lBrace + 1 >= asDoc.size() || (asDoc[lBrace + 1] != '\n' && asDoc[lBrace + 1] != '\r'));
			asDoc.insert(lBrace + 1, "\n" + asIndent + apHookCall + (bNeedsTrailingNl ? "\n" : ""));
			return;
		}

		// Lifecycle function missing: insert clean definition (before Event Creator block if present)
		tString sFunc = tString("void ") + apFuncName + "()\n{\n" + asIndent + apHookCall + "\n}\n";
		size_t lEvPos = asDoc.find("// >>> TOOLHUB_EVENTS_BEGIN");
		if(lEvPos != tString::npos)
		{
			asDoc.insert(lEvPos, sFunc + "\n");
		}
		else
		{
			while(!asDoc.empty() && (asDoc[asDoc.size() - 1] == '\n' || asDoc[asDoc.size() - 1] == '\r'))
				asDoc.erase(asDoc.size() - 1);
			if(!asDoc.empty()) asDoc += "\n\n";
			asDoc += sFunc;
		}
	}
}

tString cScriptNodeGraph::CompileRegionToHps(int alTabSpaces, bool abEmbedMetadata,
											 bool& abOutHasStart, bool& abOutHasEnter, bool& abOutHasLeave) const
{
	abOutHasStart = false;
	abOutHasEnter = false;
	abOutHasLeave = false;

	if(IsEmpty() && !mbDebugTraceEnabled)
		return "";

	tString sTab(alTabSpaces == 2 ? 2 : 4, ' ');
	tString sStartRegs;
	tString sStartBody;
	tString sEnterBody;
	tString sLeaveBody;
	tString sCallbacks;
	int lDelayCounter = 0;
	int lCbCounter = 0;
	std::set<tString> setUsedTimerFuncs;

	for(size_t i = 0; i < mvNodes.size(); ++i)
	{
		const cScriptNode& node = mvNodes[i];
		const cScriptNodeDef* pDef = FindNodeDef(node.msTypeId);
		if(pDef == NULL || !pDef->mbIsEvent) continue;

		std::set<int> setVisited;
		setVisited.insert(node.mlId);

		auto MakeEventTrace = [&](const tString& asInd) -> tString
		{
			if(!mbDebugTraceEnabled || node.msTypeId == "StickyNote") return "";
			tString sTag = "[Event #" + cString::ToString(node.mlId) + "] " + pDef->msTitle;
			if(!node.mvParamValues.empty() && !node.mvParamValues[0].empty())
				sTag += " (" + node.mvParamValues[0] + ")";
			return asInd + "AddDebugMessage(" + EscapeAsString(sTag) + ", false);\n";
		};

		if(node.msTypeId == "OnStart")
		{
			sStartBody += MakeEventTrace(sTab);
			EmitPinTargets(node.mlId, 0, sTab, sTab, sStartBody, sCallbacks, lDelayCounter, setVisited);
		}
		else if(node.msTypeId == "OnEnter")
		{
			sEnterBody += MakeEventTrace(sTab);
			EmitPinTargets(node.mlId, 0, sTab, sTab, sEnterBody, sCallbacks, lDelayCounter, setVisited);
		}
		else if(node.msTypeId == "OnLeave")
		{
			sLeaveBody += MakeEventTrace(sTab);
			EmitPinTargets(node.mlId, 0, sTab, sTab, sLeaveBody, sCallbacks, lDelayCounter, setVisited);
		}
		else if(node.msTypeId == "OnPlayerCollide")
		{
			tString sFunc = "TH_Collide_" + cString::ToString(++lCbCounter);
			sStartRegs += sTab + "AddEntityCollideCallback(\"Player\", "
					   + EscapeAsString(GetParam(node, 0)) + ", "
					   + EscapeAsString(sFunc) + ", "
					   + FormatBoolLiteral(GetParam(node, 1), true) + ", "
					   + FormatIntLiteral(GetParam(node, 2), "1") + ");\n";

			tString sBody = MakeEventTrace(sTab);
			EmitPinTargets(node.mlId, 0, sTab, sTab, sBody, sCallbacks, lDelayCounter, setVisited);
			sCallbacks += "\nvoid " + sFunc + "(string &in asParent, string &in asChild, int alState)\n{\n" + sBody + "}\n";
		}
		else if(node.msTypeId == "OnEntityCollide")
		{
			tString sFunc = "TH_EntCollide_" + cString::ToString(++lCbCounter);
			sStartRegs += sTab + "AddEntityCollideCallback("
					   + EscapeAsString(GetParam(node, 0)) + ", "
					   + EscapeAsString(GetParam(node, 1)) + ", "
					   + EscapeAsString(sFunc) + ", "
					   + FormatBoolLiteral(GetParam(node, 2), true) + ", "
					   + FormatIntLiteral(GetParam(node, 3), "1") + ");\n";

			tString sBody = MakeEventTrace(sTab);
			EmitPinTargets(node.mlId, 0, sTab, sTab, sBody, sCallbacks, lDelayCounter, setVisited);
			sCallbacks += "\nvoid " + sFunc + "(string &in asParent, string &in asChild, int alState)\n{\n" + sBody + "}\n";
		}
		else if(node.msTypeId == "OnUseItem")
		{
			tString sFunc = "TH_UseItem_" + cString::ToString(++lCbCounter);
			sStartRegs += sTab + "AddUseItemCallback(\"\", "
					   + EscapeAsString(GetParam(node, 0)) + ", "
					   + EscapeAsString(GetParam(node, 1)) + ", "
					   + EscapeAsString(sFunc) + ", "
					   + FormatBoolLiteral(GetParam(node, 2), true) + ");\n";

			tString sBody = MakeEventTrace(sTab);
			EmitPinTargets(node.mlId, 0, sTab, sTab, sBody, sCallbacks, lDelayCounter, setVisited);
			sCallbacks += "\nvoid " + sFunc + "(string &in asItem, string &in asEntity)\n{\n" + sBody + "}\n";
		}
		else if(node.msTypeId == "OnInteract")
		{
			tString sFunc = "TH_Interact_" + cString::ToString(++lCbCounter);
			sStartRegs += sTab + "SetEntityPlayerInteractCallback("
					   + EscapeAsString(GetParam(node, 0)) + ", "
					   + EscapeAsString(sFunc) + ", "
					   + FormatBoolLiteral(GetParam(node, 1), false) + ");\n";

			tString sBody = MakeEventTrace(sTab);
			EmitPinTargets(node.mlId, 0, sTab, sTab, sBody, sCallbacks, lDelayCounter, setVisited);
			sCallbacks += "\nvoid " + sFunc + "(string &in asEntity)\n{\n" + sBody + "}\n";
		}
		else if(node.msTypeId == "OnPickup")
		{
			tString sFunc = "TH_Pickup_" + cString::ToString(++lCbCounter);
			sStartRegs += sTab + "SetEntityCallbackFunc("
					   + EscapeAsString(GetParam(node, 0)) + ", "
					   + EscapeAsString(sFunc) + ");\n";

			tString sBody = MakeEventTrace(sTab + sTab);
			EmitPinTargets(node.mlId, 0, sTab + sTab, sTab, sBody, sCallbacks, lDelayCounter, setVisited);
			sCallbacks += "\nvoid " + sFunc + "(string &in asEntity, string &in asType)\n{\n"
					   + sTab + "if(asType == \"OnPickup\")\n"
					   + sTab + "{\n" + sBody + sTab + "}\n}\n";
		}
		else if(node.msTypeId == "OnLookAt")
		{
			tString sFunc = "TH_LookAt_" + cString::ToString(++lCbCounter);
			sStartRegs += sTab + "SetEntityPlayerLookAtCallback("
					   + EscapeAsString(GetParam(node, 0)) + ", "
					   + EscapeAsString(sFunc) + ", "
					   + FormatBoolLiteral(GetParam(node, 1), true) + ");\n";

			tString sBody = MakeEventTrace(sTab + sTab);
			EmitPinTargets(node.mlId, 0, sTab + sTab, sTab, sBody, sCallbacks, lDelayCounter, setVisited);
			sCallbacks += "\nvoid " + sFunc + "(string &in asEntity, int alState)\n{\n"
					   + sTab + "if(alState == 1)\n"
					   + sTab + "{\n" + sBody + sTab + "}\n}\n";
		}
		else if(node.msTypeId == "OnConnectionState")
		{
			tString sFunc = "TH_Lever_" + cString::ToString(++lCbCounter);
			sStartRegs += sTab + "SetEntityConnectionStateChangeCallback("
					   + EscapeAsString(GetParam(node, 0)) + ", "
					   + EscapeAsString(sFunc) + ");\n";

			tString sStateStr = FormatIntLiteral(GetParam(node, 1), "1");
			tString sBody;
			if(sStateStr == "0")
			{
				sBody = MakeEventTrace(sTab);
				EmitPinTargets(node.mlId, 0, sTab, sTab, sBody, sCallbacks, lDelayCounter, setVisited);
				sCallbacks += "\nvoid " + sFunc + "(string &in asEntity, int alState)\n{\n" + sBody + "}\n";
			}
			else
			{
				sBody = MakeEventTrace(sTab + sTab);
				EmitPinTargets(node.mlId, 0, sTab + sTab, sTab, sBody, sCallbacks, lDelayCounter, setVisited);
				sCallbacks += "\nvoid " + sFunc + "(string &in asEntity, int alState)\n{\n"
						   + sTab + "if(alState == " + sStateStr + ")\n"
						   + sTab + "{\n" + sBody + sTab + "}\n}\n";
			}
		}
		else if(node.msTypeId == "OnTimer")
		{
			tString sFunc = GetParam(node, 0, "OnMyTimer");
			tString sClean;
			for(size_t c = 0; c < sFunc.size(); ++c)
			{
				char ch = sFunc[c];
				if((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_')
					sClean.push_back(ch);
			}
			if(sClean.empty() || (sClean[0] >= '0' && sClean[0] <= '9'))
				sClean = "OnTimer_" + cString::ToString(++lCbCounter);
			if(setUsedTimerFuncs.count(sClean) > 0)
			{
				tString sBase = sClean;
				int lDup = 2;
				do { sClean = sBase + "_" + cString::ToString(lDup++); } while(setUsedTimerFuncs.count(sClean) > 0);
			}
			setUsedTimerFuncs.insert(sClean);

			tString sBody = MakeEventTrace(sTab);
			EmitPinTargets(node.mlId, 0, sTab, sTab, sBody, sCallbacks, lDelayCounter, setVisited);
			sCallbacks += "\nvoid " + sClean + "(string &in asTimer)\n{\n" + sBody + "}\n";
		}
		else if(node.msTypeId == "OnCombineItems")
		{
			tString sFunc = "TH_Combine_" + cString::ToString(++lCbCounter);
			sStartRegs += sTab + "AddCombineCallback(\"\", "
					   + EscapeAsString(GetParam(node, 0)) + ", "
					   + EscapeAsString(GetParam(node, 1)) + ", "
					   + EscapeAsString(sFunc) + ", "
					   + FormatBoolLiteral(GetParam(node, 2), true) + ");\n";

			tString sBody = MakeEventTrace(sTab);
			EmitPinTargets(node.mlId, 0, sTab, sTab, sBody, sCallbacks, lDelayCounter, setVisited);
			sCallbacks += "\nvoid " + sFunc + "(string &in asItemA, string &in asItemB)\n{\n" + sBody + "}\n";
		}
		else if(node.msTypeId == "OnLanternLit")
		{
			tString sFunc = "TH_LanternLit_" + cString::ToString(++lCbCounter);
			sStartRegs += sTab + "SetLanternLitCallback(" + EscapeAsString(sFunc) + ");\n";

			tString sLitBody   = MakeEventTrace(sTab + sTab);
			tString sUnlitBody = MakeEventTrace(sTab + sTab);
			EmitPinTargets(node.mlId, 0, sTab + sTab, sTab, sLitBody, sCallbacks, lDelayCounter, setVisited);
			EmitPinTargets(node.mlId, 1, sTab + sTab, sTab, sUnlitBody, sCallbacks, lDelayCounter, setVisited);
			sCallbacks += "\nvoid " + sFunc + "(bool abLit)\n{\n"
					   + sTab + "if(abLit)\n" + sTab + "{\n" + sLitBody + sTab + "}\n"
					   + sTab + "else\n" + sTab + "{\n" + sUnlitBody + sTab + "}\n}\n";
		}
		else if(node.msTypeId == "OnEffectVoiceOver")
		{
			tString sFunc = "TH_VoiceOver_" + cString::ToString(++lCbCounter);
			sStartRegs += sTab + "SetEffectVoiceOverCallback(" + EscapeAsString(sFunc) + ");\n";

			tString sBody = MakeEventTrace(sTab);
			EmitPinTargets(node.mlId, 0, sTab, sTab, sBody, sCallbacks, lDelayCounter, setVisited);
			sCallbacks += "\nvoid " + sFunc + "()\n{\n" + sBody + "}\n";
		}
		else if(node.msTypeId == "OnMultiSliderState")
		{
			tString sFunc = "TH_MultiSlider_" + cString::ToString(++lCbCounter);
			sStartRegs += sTab + "SetMultiSliderCallback(" + EscapeAsString(GetParam(node, 0)) + ", " + EscapeAsString(sFunc) + ");\n";

			int lTarget = cString::ToInt(GetParam(node, 1, "-99").c_str(), -99);
			if(lTarget == -99)
			{
				tString sBody = MakeEventTrace(sTab);
				EmitPinTargets(node.mlId, 0, sTab, sTab, sBody, sCallbacks, lDelayCounter, setVisited);
				sCallbacks += "\nvoid " + sFunc + "(string &in asEntity, int alState)\n{\n" + sBody + "}\n";
			}
			else
			{
				tString sBody = MakeEventTrace(sTab + sTab);
				EmitPinTargets(node.mlId, 0, sTab + sTab, sTab, sBody, sCallbacks, lDelayCounter, setVisited);
				sCallbacks += "\nvoid " + sFunc + "(string &in asEntity, int alState)\n{\n"
						   + sTab + "if(alState == " + cString::ToString(lTarget) + ")\n"
						   + sTab + "{\n" + sBody + sTab + "}\n}\n";
			}
		}
	}

	abOutHasStart = (!sStartRegs.empty() || !sStartBody.empty());
	abOutHasEnter = !sEnterBody.empty();
	abOutHasLeave = !sLeaveBody.empty();

	tString sOut;
	sOut += kNodesRegionBegin;
	sOut += "\n";

	if(abOutHasStart)
	{
		sOut += "\nvoid TH_Nodes_OnStart()\n{\n";
		if(!sStartRegs.empty()) sOut += sStartRegs;
		if(!sStartRegs.empty() && !sStartBody.empty()) sOut += "\n";
		if(!sStartBody.empty()) sOut += sStartBody;
		sOut += "}\n";
	}
	if(abOutHasEnter)
	{
		sOut += "\nvoid TH_Nodes_OnEnter()\n{\n";
		sOut += sEnterBody;
		sOut += "}\n";
	}
	if(abOutHasLeave)
	{
		sOut += "\nvoid TH_Nodes_OnLeave()\n{\n";
		sOut += sLeaveBody;
		sOut += "}\n";
	}
	if(!sCallbacks.empty())
		sOut += sCallbacks;

	if(abEmbedMetadata)
		sOut += "\n" + SerializeMetadataBlock() + "\n";

	sOut += kNodesRegionEnd;
	sOut += "\n";
	return sOut;
}

tString cScriptNodeGraph::MergeIntoHpsDocument(const tString& asCurrentDoc, int alTabSpaces) const
{
	tString sTab(alTabSpaces == 2 ? 2 : 4, ' ');
	tString sDoc = asCurrentDoc;

	// 1. Strip any existing managed Visual Nodes code region (preserving all manual code outside it!)
	bool bHadManagedRegion = false;
	size_t lRegBeg = sDoc.find(kNodesRegionTag);
	if(lRegBeg != tString::npos)
	{
		size_t lRegEnd = sDoc.find(kNodesRegionEnd, lRegBeg);
		if(lRegEnd != tString::npos)
		{
			bHadManagedRegion = true;
			lRegEnd += strlen(kNodesRegionEnd);
			while(lRegEnd < sDoc.size() && (sDoc[lRegEnd] == '\r' || sDoc[lRegEnd] == '\n')) ++lRegEnd;
			while(lRegBeg > 0 && (sDoc[lRegBeg - 1] == '\n' || sDoc[lRegBeg - 1] == '\r')) --lRegBeg;
			bool bHasBefore = (lRegBeg > 0);
			bool bHasAfter  = (lRegEnd < sDoc.size());
			sDoc.erase(lRegBeg, lRegEnd - lRegBeg);
			if(bHasBefore && bHasAfter)
				sDoc.insert(lRegBeg, "\n\n");
		}
	}

	// 2. One-time safe migration for legacy Toolhub <= 1.5.2 .hps files that had bare @TOOLHUB_NODES_BEGIN
	//    without managed region markers: strip old generated metadata & TH_* node helpers only,
	//    while preserving 100% of any user-written manual code!
	if(!bHadManagedRegion)
	{
		size_t lMetaBeg = sDoc.rfind(kMetaBegin);
		if(lMetaBeg != tString::npos)
		{
			size_t lMetaEnd = sDoc.find(kMetaEnd, lMetaBeg);
			if(lMetaEnd != tString::npos)
			{
				// Extract previous legacy graph before stripping so we know exact legacy OnStart/OnEnter/OnLeave lines
				cScriptNodeGraph oldGraph;
				oldGraph.DeserializeFromHpsText(sDoc);

				lMetaEnd += strlen(kMetaEnd);
				while(lMetaEnd < sDoc.size() && (sDoc[lMetaEnd] == '\r' || sDoc[lMetaEnd] == '\n')) ++lMetaEnd;
				while(lMetaBeg > 0 && (sDoc[lMetaBeg - 1] == '\n' || sDoc[lMetaBeg - 1] == '\r')) --lMetaBeg;
				bool bHasBefore = (lMetaBeg > 0);
				bool bHasAfter  = (lMetaEnd < sDoc.size());
				sDoc.erase(lMetaBeg, lMetaEnd - lMetaBeg);
				if(bHasBefore && bHasAfter)
					sDoc.insert(lMetaBeg, "\n\n");

				StripLineWithExactTrim(sDoc, "// Generated by HPL2 Toolhub Visual Node Script Editor");

				static const char* kLegacyFuncPrefixes[] = {
					"void TH_Collide_", "void TH_EntCollide_", "void TH_UseItem_", "void TH_Interact_",
					"void TH_Pickup_", "void TH_LookAt_", "void TH_Lever_", "void TH_Combine_",
					"void TH_LanternLit_", "void TH_VoiceOver_", "void TH_MultiSlider_", "void TH_Delay_"
				};
				for(size_t k = 0; k < sizeof(kLegacyFuncPrefixes) / sizeof(kLegacyFuncPrefixes[0]); ++k)
					StripLegacyTopLevelFuncByPrefix(sDoc, kLegacyFuncPrefixes[k]);

				// Also strip legacy OnTimer functions that belonged to the old node graph so they don't duplicate
				for(size_t n = 0; n < oldGraph.mvNodes.size(); ++n)
				{
					if(oldGraph.mvNodes[n].msTypeId == "OnTimer")
					{
						tString sRaw = GetParam(oldGraph.mvNodes[n], 0, "OnMyTimer");
						tString sClean;
						for(size_t c = 0; c < sRaw.size(); ++c)
						{
							char ch = sRaw[c];
							if((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_')
								sClean.push_back(ch);
						}
						if(!sClean.empty() && !(sClean[0] >= '0' && sClean[0] <= '9'))
							StripLegacyTopLevelFuncByPrefix(sDoc, "void " + sClean + "(string &in asTimer)");
					}
				}

				// Strip exact verbatim lines that oldGraph had emitted into OnStart / OnEnter / OnLeave
				// (manual user lines never match these exact legacy node lines, so manual code stays untouched!)
				bool bOldS = false, bOldE = false, bOldL = false;
				tString sOldReg = oldGraph.CompileRegionToHps(alTabSpaces, false, bOldS, bOldE, bOldL);
				auto ExtractFuncTrimmedLines = [&](const char* apFn, std::set<tString>& asetOut)
				{
					size_t lO = FindLifecycleFuncOpenBrace(sOldReg, apFn);
					size_t lC = FindMatchingCloseBrace(sOldReg, lO);
					if(lO == tString::npos || lC == tString::npos || lC <= lO + 1) return;
					tString sB = sOldReg.substr(lO + 1, lC - (lO + 1));
					size_t p = 0;
					while(p < sB.size())
					{
						size_t nl = sB.find('\n', p);
						tString sLn = (nl == tString::npos) ? sB.substr(p) : sB.substr(p, nl - p);
						size_t a = 0, b = sLn.size();
						while(a < b && (sLn[a] == ' ' || sLn[a] == '\t' || sLn[a] == '\r')) ++a;
						while(b > a && (sLn[b - 1] == ' ' || sLn[b - 1] == '\t' || sLn[b - 1] == '\r')) --b;
						if(b > a)
						{
							tString sT = sLn.substr(a, b - a);
							// Never strip structural braces/keywords that could belong to user manual code!
							if(sT != "{" && sT != "}" && sT != "else" && sT != "else {")
								asetOut.insert(sT);
						}
						if(nl == tString::npos) break;
						p = nl + 1;
					}
				};
				std::set<tString> setOldStart, setOldEnter, setOldLeave;
				ExtractFuncTrimmedLines("TH_Nodes_OnStart", setOldStart);
				ExtractFuncTrimmedLines("TH_Nodes_OnEnter", setOldEnter);
				ExtractFuncTrimmedLines("TH_Nodes_OnLeave", setOldLeave);
				StripLegacyLinesInLifecycleFunc(sDoc, "OnStart", setOldStart);
				StripLegacyLinesInLifecycleFunc(sDoc, "OnEnter", setOldEnter);
				StripLegacyLinesInLifecycleFunc(sDoc, "OnLeave", setOldLeave);
			}
		}
	}

	// 3. Compile fresh managed region for current node graph
	bool bHasStart = false, bHasEnter = false, bHasLeave = false;
	tString sRegion = CompileRegionToHps(alTabSpaces, true, bHasStart, bHasEnter, bHasLeave);

	// 4. If document is completely empty and we have nodes, scaffold clean standard HPL2 lifecycle stubs
	bool bDocBlank = true;
	for(size_t i = 0; i < sDoc.size(); ++i)
	{
		if(sDoc[i] != ' ' && sDoc[i] != '\t' && sDoc[i] != '\r' && sDoc[i] != '\n')
		{
			bDocBlank = false;
			break;
		}
	}
	if(bDocBlank && !sRegion.empty())
	{
		sDoc = "void OnStart()\n{\n}\n\nvoid OnEnter()\n{\n}\n\nvoid OnLeave()\n{\n}\n";
	}

	// 5. Upsert or cleanly remove 1-line lifecycle hooks inside OnStart / OnEnter / OnLeave
	EnsureLifecycleHook(sDoc, "OnStart", "TH_Nodes_OnStart();", sTab, bHasStart);
	EnsureLifecycleHook(sDoc, "OnEnter", "TH_Nodes_OnEnter();", sTab, bHasEnter);
	EnsureLifecycleHook(sDoc, "OnLeave", "TH_Nodes_OnLeave();", sTab, bHasLeave);

	if(sRegion.empty())
		return sDoc;

	// 6. Insert fresh managed Visual Nodes block (right before Event Creator block if present, else at bottom)
	size_t lEvPos = sDoc.find("// >>> TOOLHUB_EVENTS_BEGIN");
	if(lEvPos != tString::npos)
	{
		while(lEvPos > 0 && (sDoc[lEvPos - 1] == '\n' || sDoc[lEvPos - 1] == '\r')) --lEvPos;
		tString sPrefix = (lEvPos > 0) ? "\n\n" : "";
		sDoc.insert(lEvPos, sPrefix + sRegion + "\n");
	}
	else
	{
		while(!sDoc.empty() && (sDoc[sDoc.size() - 1] == '\n' || sDoc[sDoc.size() - 1] == '\r'))
			sDoc.erase(sDoc.size() - 1);
		if(!sDoc.empty())
			sDoc += "\n\n";
		sDoc += sRegion;
	}

	return sDoc;
}

//--------------------------------------------------------------------
// Single-file Comment Block Serialization
//--------------------------------------------------------------------

tString cScriptNodeGraph::EscapeMetaField(const tString& asRaw)
{
	tString s;
	s.reserve(asRaw.size() + 4);
	for(size_t i = 0; i < asRaw.size(); ++i)
	{
		char c = asRaw[i];
		if(c == '%') s += "%25";
		else if(c == '|') s += "%7C";
		else if(c == '\n') s += "%0A";
		else if(c == '\r') continue;
		else if(c == '*' && i + 1 < asRaw.size() && asRaw[i + 1] == '/')
		{
			s += "%2A";
		}
		else s.push_back(c);
	}
	return s;
}

tString cScriptNodeGraph::UnescapeMetaField(const tString& asRaw)
{
	tString s;
	s.reserve(asRaw.size());
	for(size_t i = 0; i < asRaw.size(); ++i)
	{
		if(asRaw[i] == '%' && i + 2 < asRaw.size())
		{
			tString sHex = asRaw.substr(i + 1, 2);
			if(sHex == "25") { s.push_back('%'); i += 2; continue; }
			if(sHex == "7C" || sHex == "7c") { s.push_back('|'); i += 2; continue; }
			if(sHex == "0A" || sHex == "0a") { s.push_back('\n'); i += 2; continue; }
			if(sHex == "2A" || sHex == "2a") { s.push_back('*'); i += 2; continue; }
		}
		s.push_back(asRaw[i]);
	}
	return s;
}

tString cScriptNodeGraph::SerializeMetadataBlock() const
{
	tString s;
	s += kMetaBegin;
	s += "\nV1\n";
	if(mbDebugTraceEnabled)
		s += "OPT|DBG|1\n";

	for(size_t i = 0; i < mvNodes.size(); ++i)
	{
		const cScriptNode& n = mvNodes[i];
		char posBuf[64];
		snprintf(posBuf, sizeof(posBuf), "%.1f|%.1f", n.mfX, n.mfY);
		s += "N|" + cString::ToString(n.mlId) + "|" + EscapeMetaField(n.msTypeId) + "|" + posBuf;
		for(size_t p = 0; p < n.mvParamValues.size(); ++p)
			s += "|" + EscapeMetaField(n.mvParamValues[p]);
		s += "\n";
		if(n.mfCustomW > 1.0f || n.mfCustomH > 1.0f)
		{
			char szBuf[64];
			snprintf(szBuf, sizeof(szBuf), "%.1f|%.1f", n.mfCustomW, n.mfCustomH);
			s += "SZ|" + cString::ToString(n.mlId) + "|" + szBuf + "\n";
		}
	}

	for(size_t i = 0; i < mvLinks.size(); ++i)
	{
		const cScriptNodeLink& l = mvLinks[i];
		s += "E|" + cString::ToString(l.mlFromNodeId) + "|" + cString::ToString(l.mlFromPinIdx) + "|" + cString::ToString(l.mlToNodeId) + "\n";
	}

	for(size_t i = 0; i < mvGroups.size(); ++i)
	{
		const cScriptNodeGroup& g = mvGroups[i];
		char buf[128];
		snprintf(buf, sizeof(buf), "%.3f|%.3f|%.3f|%.1f|%.1f|%.1f|%.1f",
			g.mColor.r, g.mColor.g, g.mColor.b, g.mfX, g.mfY, g.mfW, g.mfH);
		tString sMembers;
		for(size_t m = 0; m < g.mvMemberNodeIds.size(); ++m)
		{
			if(m > 0) sMembers += ",";
			sMembers += cString::ToString(g.mvMemberNodeIds[m]);
		}
		s += "G|" + cString::ToString(g.mlId) + "|" + EscapeMetaField(g.msTitle) + "|" + buf + "|" + sMembers + "\n";
	}

	s += kMetaEnd;
	return s;
}

bool cScriptNodeGraph::HasEmbeddedGraph(const tString& asHpsText)
{
	size_t lStart = asHpsText.rfind(kMetaBegin);
	if(lStart == tString::npos) return false;
	size_t lEnd = asHpsText.find(kMetaEnd, lStart);
	return (lEnd != tString::npos);
}

bool cScriptNodeGraph::DeserializeFromHpsText(const tString& asHpsText)
{
	size_t lStart = asHpsText.rfind(kMetaBegin);
	if(lStart == tString::npos) return false;
	size_t lEnd = asHpsText.find(kMetaEnd, lStart);
	if(lEnd == tString::npos) return false;

	Clear();

	size_t lPos = asHpsText.find('\n', lStart);
	if(lPos == tString::npos || lPos >= lEnd) return false;
	++lPos;

	int lMaxId = 0;
	int lMaxGroupId = 0;
	std::vector<cScriptNodeLink> vRawLinks;
	struct sDeferredSize { int mlId; float mfW; float mfH; };
	std::vector<sDeferredSize> vDeferredSizes;

	while(lPos < lEnd)
	{
		size_t lNL = asHpsText.find('\n', lPos);
		if(lNL == tString::npos || lNL > lEnd) lNL = lEnd;

		tString sLine = asHpsText.substr(lPos, lNL - lPos);
		while(!sLine.empty() && sLine[sLine.size() - 1] == '\r')
			sLine.erase(sLine.size() - 1);

		lPos = lNL + 1;
		if(sLine.empty() || sLine == "V1" || sLine == "V2") continue;

		// Split by '|' preserving empty fields
		std::vector<tString> vFields;
		size_t fStart = 0;
		while(true)
		{
			size_t fBar = sLine.find('|', fStart);
			if(fBar == tString::npos)
			{
				vFields.push_back(sLine.substr(fStart));
				break;
			}
			vFields.push_back(sLine.substr(fStart, fBar - fStart));
			fStart = fBar + 1;
		}

		if(vFields.size() >= 3 && vFields[0] == "OPT")
		{
			if(vFields[1] == "DBG")
				mbDebugTraceEnabled = (vFields[2] == "1" || vFields[2] == "true");
		}
		else if(vFields.size() >= 4 && vFields[0] == "SZ")
		{
			sDeferredSize ds;
			ds.mlId = cString::ToInt(vFields[1].c_str(), 0);
			ds.mfW  = cString::ToFloat(vFields[2].c_str(), 0.0f);
			ds.mfH  = cString::ToFloat(vFields[3].c_str(), 0.0f);
			if(ds.mlId > 0) vDeferredSizes.push_back(ds);
		}
		else if(vFields.size() >= 5 && vFields[0] == "N")
		{
			int lId = cString::ToInt(vFields[1].c_str(), 0);
			tString sTypeId = UnescapeMetaField(vFields[2]);
			const cScriptNodeDef* pDef = FindNodeDef(sTypeId);
			if(lId > 0 && pDef != NULL)
			{
				cScriptNode node;
				node.mlId = lId;
				node.msTypeId = pDef->msTypeId;
				node.mfX = cString::ToFloat(vFields[3].c_str(), 100.0f);
				node.mfY = cString::ToFloat(vFields[4].c_str(), 100.0f);
				node.mvParamValues.resize(pDef->mvParams.size());
				for(size_t p = 0; p < pDef->mvParams.size(); ++p)
				{
					if(5 + p < vFields.size())
						node.mvParamValues[p] = UnescapeMetaField(vFields[5 + p]);
					else
						node.mvParamValues[p] = pDef->mvParams[p].msDefaultValue;
				}
				mvNodes.push_back(node);
				if(lId > lMaxId) lMaxId = lId;
			}
		}
		else if(vFields.size() >= 4 && vFields[0] == "E")
		{
			int lFrom = cString::ToInt(vFields[1].c_str(), -1);
			int lPin  = cString::ToInt(vFields[2].c_str(), 0);
			int lTo   = cString::ToInt(vFields[3].c_str(), -1);
			if(lFrom > 0 && lTo > 0 && lFrom != lTo)
				vRawLinks.push_back(cScriptNodeLink(lFrom, lPin, lTo));
		}
		else if(vFields.size() >= 10 && vFields[0] == "G")
		{
			int lGid = cString::ToInt(vFields[1].c_str(), 0);
			if(lGid > 0)
			{
				cScriptNodeGroup g;
				g.mlId    = lGid;
				g.msTitle = UnescapeMetaField(vFields[2]);
				g.mColor  = cColor(
					cString::ToFloat(vFields[3].c_str(), 0.231f),
					cString::ToFloat(vFields[4].c_str(), 0.510f),
					cString::ToFloat(vFields[5].c_str(), 0.965f), 1.0f);
				g.mfX = cString::ToFloat(vFields[6].c_str(), 0.0f);
				g.mfY = cString::ToFloat(vFields[7].c_str(), 0.0f);
				g.mfW = cString::ToFloat(vFields[8].c_str(), 320.0f);
				g.mfH = cString::ToFloat(vFields[9].c_str(), 200.0f);
				if(vFields.size() >= 11 && !vFields[10].empty())
				{
					size_t mStart = 0;
					while(mStart < vFields[10].size())
					{
						size_t mComma = vFields[10].find(',', mStart);
						tString sNum = (mComma == tString::npos) ? vFields[10].substr(mStart) : vFields[10].substr(mStart, mComma - mStart);
						int lMid = cString::ToInt(sNum.c_str(), 0);
						if(lMid > 0) g.mvMemberNodeIds.push_back(lMid);
						if(mComma == tString::npos) break;
						mStart = mComma + 1;
					}
				}
				mvGroups.push_back(g);
				if(lGid > lMaxGroupId) lMaxGroupId = lGid;
			}
		}
	}

	mlNextId = lMaxId + 1;
	mlNextGroupId = lMaxGroupId + 1;

	// Apply deferred node sizes (works regardless of SZ| ordering relative to N|)
	for(size_t i = 0; i < vDeferredSizes.size(); ++i)
	{
		if(cScriptNode* pSzNode = FindNode(vDeferredSizes[i].mlId))
		{
			pSzNode->mfCustomW = vDeferredSizes[i].mfW;
			pSzNode->mfCustomH = vDeferredSizes[i].mfH;
		}
	}

	// Re-apply links via Connect() to validate pin bounds, non-event targets, and deduplication
	for(size_t i = 0; i < vRawLinks.size(); ++i)
		Connect(vRawLinks[i].mlFromNodeId, vRawLinks[i].mlFromPinIdx, vRawLinks[i].mlToNodeId);

	// Prune any dangling group members
	for(size_t i = 0; i < mvGroups.size(); ++i)
	{
		std::vector<int>& vMem = mvGroups[i].mvMemberNodeIds;
		for(size_t m = vMem.size(); m > 0; --m)
		{
			if(FindNode(vMem[m - 1]) == NULL)
				vMem.erase(vMem.begin() + (m - 1));
		}
	}

	return true;
}
