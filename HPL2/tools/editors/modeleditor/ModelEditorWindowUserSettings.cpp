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

#include "ModelEditorWindowUserSettings.h"
#include "ModelEditor.h"
#include "ModelEditorWorld.h"
#include "../common/EditorUserClassDefinitionManager.h"

#include <algorithm>
#include <cctype>
#include <map>

//-------------------------------------------------------------------

namespace
{
	struct sVarCardRow
	{
		cWidgetFrame* mpCard;
		cWidgetFrame* mpModBar;
		cWidgetLabel* mpLblName;
		cWidgetLabel* mpLblType;
		cWidgetLabel* mpLblDesc;
		iEditorVarInput* mpVarInput;
		tString msSearchKey;
		float mfHeight;
	};

	static tString ToLowerAscii(const tString& asIn)
	{
		tString s = asIn;
		for(size_t i = 0; i < s.size(); ++i)
			s[i] = (char)tolower((unsigned char)s[i]);
		return s;
	}

	static tWString GetVarTypeTag(iEditorVar* apVar)
	{
		if(apVar == NULL) return _W("VAR");
		if(dynamic_cast<cEditorVarFile*>(apVar) != NULL)
			return _W("FILE");
		switch(apVar->GetType())
		{
		case eVariableType_Bool:   return _W("BOOL");
		case eVariableType_Int:    return _W("INT");
		case eVariableType_Float:  return _W("FLOAT");
		case eVariableType_String: return _W("TEXT");
		case eVariableType_Vec2:   return _W("VEC2");
		case eVariableType_Vec3:   return _W("VEC3");
		case eVariableType_Color:  return _W("COLOR");
		case eVariableType_Enum:   return _W("LIST");
		default:                   return _W("VAR");
		}
	}

	static bool IsVarValueModified(cEditorVarInstance* apVar)
	{
		if(apVar == NULL || apVar->GetVarType() == NULL) return false;
		const tWString& sCur = apVar->GetValue();
		const tWString& sDef = apVar->GetVarType()->GetDefaultValue();
		if(sCur == sDef) return false;

		// Treat equivalent float formatting (e.g. "0" vs "0.0") as unmodified
		eVariableType t = apVar->GetVarType()->GetType();
		if(t == eVariableType_Float)
		{
			float a = cString::ToFloat(cString::To8Char(sCur).c_str(), 0.0f);
			float b = cString::ToFloat(cString::To8Char(sDef).c_str(), 0.0f);
			return fabsf(a - b) > 1e-4f;
		}
		if(t == eVariableType_Bool)
		{
			return cString::ToBool(cString::To8Char(sCur).c_str(), false) !=
				   cString::ToBool(cString::To8Char(sDef).c_str(), false);
		}
		return true;
	}

	static tWString LookupEntityClassGuide(const tString& asType, const tString& asSubType)
	{
		tString sKey = ToLowerAscii(asType) + "/" + ToLowerAscii(asSubType);
		tString sType = ToLowerAscii(asType);

		if(sKey == "object/swingdoor" || sType == "swingdoor")
			return _W("Hinged door players can push, pull, lock with keys, or slam shut. Pair with a Hinge Joint and solid Body.");
		if(sKey == "object/static")
			return _W("Immovable physics prop or architectural entity that collides with the world without being moved by the player.");
		if(sKey == "object/grab")
			return _W("Lightweight prop the player can pick up, carry, rotate, and throw (boxes, books, bottles, chairs).");
		if(sKey == "object/push")
			return _W("Heavy physics object the player pushes or pulls along the ground rather than lifting into the air.");
		if(sKey == "object/slide")
			return _W("Sliding drawer, hatch, or panel constrained along a Slider Joint that the player drags open/closed.");
		if(sKey == "object/moveobject" || sType == "moveobject")
			return _W("Script-driven moving door, gate, elevator, or piston animated smoothly between open/closed states.");
		if(sKey == "object/lever" || sType == "lever")
			return _W("Pivoting lever on a Hinge Joint that snaps to Min/Max states and triggers connection callbacks.");
		if(sKey == "object/wheel" || sType == "wheel")
			return _W("Rotary valve or crank on a Hinge Joint turned by the player to open gates or drive machinery.");
		if(sKey == "object/multislider" || sType == "multislider")
			return _W("Multi-notch sliding mechanism (e.g. puzzle switch) that snaps into discrete states along a Slider Joint.");
		if(sKey == "object/leveldoor" || sType == "leveldoor")
			return _W("Door that transitions the player to another .map file when interacted with.");
		if(sKey == "object/slidedoor" || sType == "slidedoor")
			return _W("Sliding door driven along a linear axis with optional locking and open/close sounds.");
		if(sKey == "object/lamp" || sType == "lamp")
			return _W("Light-emitting fixture (candle, torch, sconce) that can be lit with tinderboxes or toggled in scripts.");
		if(sKey == "object/chair" || sType == "chair")
			return _W("Movable chair or bench with player-push/grab physics tuning.");
		if(sKey == "object/chest" || sType == "chest")
			return _W("Hinged storage chest or lid with interactive opening and optional lock settings.");
		if(sKey == "object/button" || sType == "button")
			return _W("Simple pressable button prop that triggers a callback or connected entity when clicked.");

		if(sKey == "item/puzzle")
			return _W("Inventory key or puzzle item picked up by the player and used on doors, mechanisms, or areas via scripts.");
		if(sKey == "item/note")
			return _W("Readable note that opens the Note viewer and records an entry in the player's journal.");
		if(sKey == "item/diary")
			return _W("Voiced diary pickup that plays narration and adds an entry to the player's journal.");
		if(sKey == "item/tinderbox")
			return _W("Consumable tinderbox pickup added to the player's inventory for lighting lamps.");
		if(sKey == "item/oil")
			return _W("Lantern oil canister pickup that refills the player's lantern oil reserve.");
		if(sKey == "item/lantern")
			return _W("The player's handheld lantern pickup.");
		if(sKey == "item/coins")
			return _W("Collectible currency/treasure item pickup.");
		if(sKey == "item/health")
			return _W("Laudanum/health potion pickup that restores player health.");
		if(sKey == "item/sanity")
			return _W("Sanity potion pickup that restores player sanity.");
		if(sType == "item")
			return _W("Collectible item entity that the player can pick up into inventory or inspect.");

		if(sType == "enemy" || sType.find("enemy_") == 0)
			return _W("AI monster or creature with patrol/chase logic, senses, health, attack animations, and ambient sounds.");
		if(sType == "npc")
			return _W("Non-hostile character entity controlled by scripted animations and dialogue.");
		if(sType == "critter" || sType.find("critter") == 0)
			return _W("Small ambient creature (rat, spider, roach) with autonomous flee/wander AI.");
		if(sType == "staticprop")
			return _W("Lightweight decorative entity (no complex gameplay logic) that supports animations, lights, and shadows.");

		return _W("Configure gameplay behavior, interaction rules, sounds, and physics limits for this entity class.");
	}

	static tWString LookupVariableDescription(iEditorVar* apVar)
	{
		if(apVar == NULL) return _W("");

		// 1. Prefer an explicit non-empty description from EntityTypes.cfg
		tWString sCfgDesc = apVar->GetDescription();
		if(sCfgDesc.empty() == false && sCfgDesc != _W(" ") && sCfgDesc != _W("-"))
			return sCfgDesc;

		// 2. Comprehensive built-in Amnesia / HPL2 variable reference dictionary
		tString sName = ToLowerAscii(cString::To8Char(apVar->GetName()));
		static std::map<tString, tWString> mapDocs;
		if(mapDocs.empty())
		{
			// Core / General entity vars
			mapDocs["health"]                  = _W("Hit points before this entity breaks or dies.");
			mapDocs["toughness"]               = _W("Damage threshold - impacts weaker than this are ignored.");
			mapDocs["maxfocusdistance"]        = _W("Max distance (meters) at which the crosshair highlights this object.");
			mapDocs["maxinteractdistance"]     = _W("Max distance (meters) from which the player can interact (0 = engine default).");
			mapDocs["mainphysicsbody"]         = _W("Name of the primary physics Body used for tracking position and interactions.");
			mapDocs["showhints"]               = _W("Show on-screen interaction hints (e.g. push/pull icons) when looking at this entity.");
			mapDocs["blockslight"]             = _W("When enabled, this entity blocks AI/player light visibility checks.");
			mapDocs["staticphysics"]           = _W("Lock physics bodies in place so the entity behaves as a static collider.");
			mapDocs["isbreakable"]             = _W("Allow this entity to shatter when struck hard or damaged.");
			mapDocs["disablebreakable"]        = _W("Disable breaking even if break settings are configured.");
			mapDocs["affectedbyplayer"]        = _W("Allow player footsteps/collisions to push or disturb this object.");
			mapDocs["hasinteraction"]          = _W("Enable player interaction (crosshair icon and callbacks) on this entity.");
			mapDocs["allowstick"]              = _W("Allow stuck/latch mechanics when reaching joint limits.");

			// Breakable vars
			mapDocs["breakactive"]             = _W("Enable shattering/breaking when impact energy exceeds BreakMinEnergy.");
			mapDocs["breakonlyonmainbody"]     = _W("Only shatter when the MainPhysicsBody itself receives the impact.");
			mapDocs["breakdestroyjoints"]      = _W("Destroy attached joints when the entity breaks.");
			mapDocs["breakminenergy"]          = _W("Minimum collision impact force required to shatter this entity.");
			mapDocs["breakentity"]             = _W("Replacement broken/debris .ent file spawned when shattered.");
			mapDocs["breakentityalignbody"]    = _W("Body name used to align the spawned broken entity.");
			mapDocs["breaksound"]              = _W("Sound entity (.snt) played when the object breaks.");
			mapDocs["breakparticlesystem"]     = _W("Particle system (.ps) spawned at the break point.");
			mapDocs["breakimpulse"]            = _W("Outward physical impulse applied to broken debris pieces.");

			// Grab / Push / Slide / Physics interaction
			mapDocs["grabuseoffset"]           = _W("Hold the object at a custom grab offset relative to the camera.");
			mapDocs["grabpositionoffset"]      = _W("Local XYZ position offset while carried by the player.");
			mapDocs["grabrotationoffset"]      = _W("Local XYZ rotation offset while carried by the player.");
			mapDocs["grabusepos"]              = _W("Apply custom position offset while grabbed.");
			mapDocs["grabuserot"]              = _W("Apply custom rotation offset while grabbed.");
			mapDocs["grabforcedepth"]          = _W("Keep carried object at a fixed distance in front of the camera.");
			mapDocs["grabdepth"]               = _W("Target distance (meters) in front of the player when carried.");
			mapDocs["grabdepthinc"]            = _W("How fast scroll wheel adjusts carried distance.");
			mapDocs["grabmindepth"]            = _W("Closest distance (meters) the player can pull the carried object.");
			mapDocs["grabmaxdepth"]            = _W("Farthest distance (meters) the player can hold the carried object.");
			mapDocs["grabmassmul"]             = _W("Multiplier on perceived weight while held (lower feels lighter).");
			mapDocs["grabforcemul"]            = _W("Strength multiplier for pulling the grabbed object toward your hand.");
			mapDocs["grabtorquemul"]           = _W("Strength multiplier for rotating the object while held.");
			mapDocs["grabusecustom"]           = _W("Override default grab feel with the custom depth/force settings below.");
			mapDocs["grabcanthrow"]            = _W("Allow right-click throwing while carrying this prop.");
			mapDocs["grabcanrotate"]           = _W("Allow the player to rotate this prop while holding it.");
			mapDocs["grabshowcrosshair"]       = _W("Keep the crosshair visible while carrying this object.");
			mapDocs["pushinlookdir"]           = _W("Push object along the direction the player is looking.");
			mapDocs["pushathitpos"]            = _W("Apply push force at the exact grabbed point instead of center of mass.");
			mapDocs["pushforcemul"]            = _W("Strength of player push/pull forces on this object.");
			mapDocs["pushmaxspeed"]            = _W("Maximum speed (m/s) the player can push this object.");
			mapDocs["slideaxis"]               = _W("Axis along which this drawer/slider travels.");
			mapDocs["slidemaxspeed"]           = _W("Maximum sliding speed when dragged by the player.");

			// SwingDoor / MoveObject / Lever / Wheel
			mapDocs["closedisabled"]           = _W("Prevent the door from auto-latching shut when pushed near closed.");
			mapDocs["closeonstart"]            = _W("Start the door fully closed and latched when the map loads.");
			mapDocs["openamount"]              = _W("Initial open fraction (0.0 = closed, 1.0 = fully open).");
			mapDocs["moveaxis"]                = _W("Local axis (X, Y, or Z) along which a MoveObject translates.");
			mapDocs["moveobjecttype"]          = _W("Motion style for MoveObject (Linear slide or Angular rotation).");
			mapDocs["openacc"]                 = _W("Acceleration when opening a MoveObject.");
			mapDocs["openspeed"]               = _W("Target movement speed when opening a MoveObject.");
			mapDocs["closeacc"]                = _W("Acceleration when closing a MoveObject.");
			mapDocs["closespeed"]              = _W("Target movement speed when closing a MoveObject.");
			mapDocs["automove"]                = _W("Automatically move to target state without requiring continuous dragging.");
			mapDocs["automovestategoal"]       = _W("Target state (0..1) when AutoMove is active.");
			mapDocs["automoveacc"]             = _W("Acceleration used during AutoMove transitions.");
			mapDocs["automovespeed"]           = _W("Speed used during AutoMove transitions.");
			mapDocs["automovemaxspeed"]        = _W("Maximum speed cap during AutoMove.");
			mapDocs["stuckstate"]              = _W("Locks lever/wheel/door in Min (-1), Free (0), or Max (+1) position.");
			mapDocs["minlimitsound"]           = _W("Sound entity (.snt) played when hitting the minimum joint limit.");
			mapDocs["maxlimitsound"]           = _W("Sound entity (.snt) played when hitting the maximum joint limit.");
			mapDocs["minlimitminspeed"]        = _W("Minimum impact velocity required to trigger MinLimitSound.");
			mapDocs["minlimitmaxspeed"]        = _W("Velocity at which MinLimitSound plays at full volume.");
			mapDocs["maxlimitminspeed"]        = _W("Minimum impact velocity required to trigger MaxLimitSound.");
			mapDocs["maxlimitmaxspeed"]        = _W("Velocity at which MaxLimitSound plays at full volume.");
			mapDocs["interactsound"]           = _W("Sound entity (.snt) played when the player interacts with this object.");
			mapDocs["closesound"]              = _W("Sound entity (.snt) played when the door latches closed.");
			mapDocs["opensound"]               = _W("Sound entity (.snt) played when the door starts opening.");
			mapDocs["lockedsound"]             = _W("Sound entity (.snt) played when trying to open while locked.");
			mapDocs["moveloopsound"]           = _W("Looping sound (.snt) played while the object is moving.");
			mapDocs["movestartsound"]          = _W("One-shot sound (.snt) played when movement starts.");
			mapDocs["movestopsound"]           = _W("One-shot sound (.snt) played when movement finishes.");
			mapDocs["middleangleamount"]       = _W("Normalized angle (0..1) treated as the neutral middle state of a lever.");
			mapDocs["minstaterange"]           = _W("Angular range from minimum limit that counts as the Min (-1) state.");
			mapDocs["maxstaterange"]           = _W("Angular range from maximum limit that counts as the Max (+1) state.");
			mapDocs["spinwhenturned"]          = _W("Allow a wheel to spin freely across multiple rotations.");

			// Lamp vars
			mapDocs["canbelitbyplayer"]        = _W("Allow the player to ignite this lamp using a Tinderbox.");
			mapDocs["canbeextinguishedbyplayer"]= _W("Allow the player to put out this lamp by interacting with it.");
			mapDocs["lit"]                     = _W("Whether the lamp starts already lit when placed in a map.");
			mapDocs["litsound"]                = _W("Sound entity (.snt) played when the lamp is ignited.");
			mapDocs["extinguishedsound"]       = _W("Sound entity (.snt) played when the lamp is extinguished.");
			mapDocs["litparticlesystem"]       = _W("Particle system (.ps) active while the lamp is burning.");
			mapDocs["litbillboard"]            = _W("Billboard halo visible while the lamp is lit.");

			// Item vars
			mapDocs["subitemtypename"]         = _W("Identifier used in .lang files (ItemName_<Name> / ItemDesc_<Name>) and scripts.");
			mapDocs["imagefile"]               = _W("Inventory icon texture (.tga/.png) displayed when the player picks up this item.");
			mapDocs["picksound"]               = _W("Sound entity (.snt) played when picked up into inventory.");
			mapDocs["amount"]                  = _W("Quantity granted on pickup (e.g. oil amount, coins, or stack count).");

			// Enemy / AI vars
			mapDocs["activationdistance"]      = _W("Distance (meters) from player at which this enemy wakes up and runs AI.");
			mapDocs["autodisableafterdeath"]   = _W("Automatically deactivate enemy physics/AI after dying.");
			mapDocs["sightrange"]              = _W("Maximum distance (meters) the enemy can spot the player.");
			mapDocs["darknesssightrange"]      = _W("Reduced sight distance when the player hides in darkness.");
			mapDocs["hearvolume"]              = _W("Minimum sound loudness the enemy can hear (lower = sharper hearing).");
			mapDocs["fov"]                     = _W("Field of view cone angle (degrees) for spotting the player.");
			mapDocs["fovxmul"]                 = _W("Horizontal FOV multiplier relative to vertical sight cone.");
			mapDocs["walkspeed"]               = _W("Normal patrol/walk movement speed (m/s).");
			mapDocs["runspeed"]                = _W("Chase/sprint movement speed (m/s) when pursuing the player.");
			mapDocs["attackdamage"]            = _W("Health damage dealt to the player per melee hit.");
			mapDocs["attackrange"]             = _W("Reach distance (meters) at which the enemy swings at the player.");
			mapDocs["ambientmusic"]            = _W("Background threat music (.ogg) played while the enemy is active nearby.");
			mapDocs["searchmusic"]             = _W("Music (.ogg) played while the enemy searches for the player.");
			mapDocs["attackmusic"]             = _W("Intense chase music (.ogg) played while the enemy actively pursues the player.");
		}

		std::map<tString, tWString>::const_iterator it = mapDocs.find(sName);
		if(it != mapDocs.end())
			return it->second;

		// 3. Smart fallback description for custom / uncommon variables
		tWString sDef = apVar->GetDefaultValue();
		tWString sFallback;
		if(sName.find("sound") != tString::npos)
			sFallback = _W("Sound entity (.snt) triggered by this entity's behavior.");
		else if(sName.find("particle") != tString::npos)
			sFallback = _W("Particle system (.ps) spawned by this entity.");
		else if(sName.find("music") != tString::npos)
			sFallback = _W("Music track (.ogg) played during this entity state.");
		else if(sName.find("speed") != tString::npos)
			sFallback = _W("Movement or animation speed parameter.");
		else if(sName.find("distance") != tString::npos || sName.find("range") != tString::npos)
			sFallback = _W("Distance threshold (in meters) for this behavior.");
		else if(sName.find("time") != tString::npos || sName.find("delay") != tString::npos)
			sFallback = _W("Duration or delay (in seconds) for this behavior.");
		else if(sName.find("force") != tString::npos || sName.find("impulse") != tString::npos)
			sFallback = _W("Physics force/impulse strength applied by this entity.");
		else if(sName.find("color") != tString::npos)
			sFallback = _W("RGBA color value used by this entity.");
		else if(sName.find("entity") != tString::npos || sName.find("file") != tString::npos)
			sFallback = _W("Asset file path referenced by this entity.");
		else
			sFallback = _W("Entity property from EntityTypes.cfg.");

		if(sDef.empty() == false)
			sFallback += _W("  (Default: ") + sDef + _W(")");
		return sFallback;
	}
}

//-------------------------------------------------------------------
// Custom Modern Property Card Panel (reuses native iEditorVarInput!)
//-------------------------------------------------------------------

class cModelEditorVarCardPanel : public cEditorVarInputPanel
{
public:
	cModelEditorVarCardPanel(cEditorClassInstance* apClass)
		: cEditorVarInputPanel(apClass)
		, mfContentWidth(800.0f)
	{}

	virtual ~cModelEditorVarCardPanel()
	{
		// Base destructor deletes mvInputs and destroys mpHandle (with all child cards)
		mvRows.clear();
	}

	virtual void Create(iEditorWindow* apWindow, iWidget* apWidget)
	{
		cGuiSet* pSet = apWindow->GetSet();
		cVector2f vParentSize = apWidget->GetSize();
		cWidgetFrame* pHandleFrame = pSet->CreateWidgetFrame(cVector3f(0, 0, 0.1f), cVector2f(vParentSize.x - 18.0f, 100.0f), false, apWidget, false, false);
		pHandleFrame->SetName("ModernVarCardPanel");
		pHandleFrame->SetDrawBackground(false);
		mpHandle = pHandleFrame;

		mfContentWidth = vParentSize.x - 24.0f;
		const float fCardX = 4.0f;
		const float fCardW = mfContentWidth - 8.0f;
		const float fLeftW = fCardW * 0.54f;
		const float fInputX = fLeftW + 14.0f;

		for(int i = 0; i < mpClass->GetVarInstanceNum(); ++i)
		{
			cEditorVarInstance* pVar = mpClass->GetVarInstance(i);
			if(pVar == NULL || pVar->GetVarType() == NULL) continue;

			iEditorVar* pVarType = pVar->GetVarType();
			eVariableType eType = pVarType->GetType();
			tWString sVarName = pVar->GetName();
			tWString sDesc = LookupVariableDescription(pVarType);
			tWString sTag = GetVarTypeTag(pVarType);

			// Determine comfortable card height for this control type
			float fCardH = 56.0f;
			if(eType == eVariableType_Vec2 || eType == eVariableType_Vec3)
				fCardH = 60.0f;
			else if(sDesc.size() > 74)
				fCardH = 66.0f;

			cWidgetFrame* pCard = pSet->CreateWidgetFrame(cVector3f(fCardX, 0.0f, 0.1f), cVector2f(fCardW, fCardH), false, mpHandle);
			pCard->SetDrawBackground(true);

			// Left modified indicator strip (3px wide)
			cWidgetFrame* pModBar = pSet->CreateWidgetFrame(cVector3f(0.0f, 0.0f, 0.2f), cVector2f(3.0f, fCardH), false, pCard);
			pModBar->SetDrawBackground(true);

			// Variable name
			cWidgetLabel* pLblName = pSet->CreateWidgetLabel(cVector3f(12.0f, 7.0f, 0.2f), cVector2f(fLeftW - 68.0f, 16.0f), sVarName, pCard);
			pLblName->SetDefaultFontSize(cVector2f(12.5f));

			// Compact Type Tag on right side of left column
			cWidgetLabel* pLblType = pSet->CreateWidgetLabel(cVector3f(fLeftW - 52.0f, 8.0f, 0.2f), cVector2f(50.0f, 14.0f), sTag, pCard);
			pLblType->SetDefaultFontSize(cVector2f(10.0f));
			pLblType->SetTextAlign(eFontAlign_Right);

			// Plain-English description underneath name
			cWidgetLabel* pLblDesc = pSet->CreateWidgetLabel(cVector3f(12.0f, 25.0f, 0.2f), cVector2f(fLeftW - 14.0f, fCardH - 28.0f), sDesc, pCard);
			pLblDesc->SetDefaultFontSize(cVector2f(10.5f));
			pLblDesc->SetWordWrap(true);

			// Create native variable input widget directly inside the card
			iEditorVarInput* pInput = pVar->CreateInput(apWindow, pCard);
			if(pInput)
			{
				pInput->SetPanel(this);
				iEditorInput* pEdIn = pInput->GetInput();
				if(eType == eVariableType_Bool)
				{
					pEdIn->SetLabel(_W("Enabled"));
				}
				else
				{
					pEdIn->SetLabel(_W(""));
					pEdIn->SetLayoutStyle(eEditorInputLayoutStyle_RowLabelOnLeft);
					pEdIn->UpdateLayout();
				}

				cVector2f vInSize = pEdIn->GetSize();
				float fInY = cMath::Max(6.0f, (fCardH - vInSize.y) * 0.5f);
				float fMaxRightX = fCardW - vInSize.x - 12.0f;
				float fFinalInX = (fInputX < fMaxRightX) ? fInputX : cMath::Max(fLeftW + 4.0f, fMaxRightX);
				pEdIn->SetPosition(cVector3f(fFinalInX, fInY, 0.25f));
				pEdIn->GetHandle()->SetToolTip(sDesc);

				mvInputs.push_back(pInput);
			}

			sVarCardRow row;
			row.mpCard = pCard;
			row.mpModBar = pModBar;
			row.mpLblName = pLblName;
			row.mpLblType = pLblType;
			row.mpLblDesc = pLblDesc;
			row.mpVarInput = pInput;
			row.msSearchKey = ToLowerAscii(cString::To8Char(sVarName) + " " + cString::To8Char(sDesc) + " " + cString::To8Char(sTag));
			row.mfHeight = fCardH;
			mvRows.push_back(row);
		}

		ReflowRows("", false);
	}

	int ReflowRows(const tString& asFilterLower, bool abModifiedOnly)
	{
		float fY = 4.0f;
		int lVisibleCount = 0;

		for(size_t i = 0; i < mvRows.size(); ++i)
		{
			sVarCardRow& row = mvRows[i];
			bool bShow = true;

			if(asFilterLower.empty() == false && row.msSearchKey.find(asFilterLower) == tString::npos)
				bShow = false;
			if(bShow && abModifiedOnly)
			{
				cEditorVarInstance* pVar = row.mpVarInput ? row.mpVarInput->GetVar() : NULL;
				if(IsVarValueModified(pVar) == false)
					bShow = false;
			}

			row.mpCard->SetVisible(bShow);
			row.mpCard->SetEnabled(bShow);
			if(bShow)
			{
				row.mpCard->SetPosition(cVector3f(4.0f, fY, 0.1f));
				fY += row.mfHeight + 5.0f;
				++lVisibleCount;
			}
		}

		if(mpHandle)
			mpHandle->SetSize(cVector2f(mfContentWidth, cMath::Max(40.0f, fY + 6.0f)));

		return lVisibleCount;
	}

	void RefreshThemeAndBadges(cGuiSkin* apSkin)
	{
		bool bModern = (apSkin && apSkin->IsModernDarkTheme());
		cGuiSkinThemeColors tc;
		if(bModern) tc = apSkin->GetThemeColors();

		int lVisIdx = 0;
		for(size_t i = 0; i < mvRows.size(); ++i)
		{
			sVarCardRow& row = mvRows[i];
			cEditorVarInstance* pVar = row.mpVarInput ? row.mpVarInput->GetVar() : NULL;
			bool bMod = IsVarValueModified(pVar);

			if(bModern)
			{
				cColor colBg = (lVisIdx % 2 == 0) ? tc.mCardSurface : tc.mPanelSurface;
				row.mpCard->SetBackGroundColor(colBg);
				row.mpModBar->SetBackGroundColor(bMod ? tc.mAccent : tc.mBorderSubtle);
				row.mpLblName->SetDefaultFontColor(bMod ? tc.mAccentBright : tc.mTextTitle);
				row.mpLblType->SetDefaultFontColor(tc.mAccent);
				row.mpLblDesc->SetDefaultFontColor(tc.mTextMuted);
			}
			else
			{
				row.mpCard->SetBackGroundColor((lVisIdx % 2 == 0) ? cColor(0.86f, 0.86f, 0.86f, 1.0f) : cColor(0.80f, 0.80f, 0.80f, 1.0f));
				row.mpModBar->SetBackGroundColor(bMod ? cColor(0.2f, 0.5f, 0.9f, 1.0f) : cColor(0.65f, 0.65f, 0.65f, 1.0f));
			}

			if(row.mpCard->IsVisible())
				++lVisIdx;
		}
	}

	int GetTotalCount() const { return (int)mvRows.size(); }

	int GetModifiedCount() const
	{
		int lCount = 0;
		for(size_t i = 0; i < mvRows.size(); ++i)
		{
			cEditorVarInstance* pVar = mvRows[i].mpVarInput ? mvRows[i].mpVarInput->GetVar() : NULL;
			if(IsVarValueModified(pVar))
				++lCount;
		}
		return lCount;
	}

	void ResetAllToDefaults()
	{
		for(size_t i = 0; i < mvRows.size(); ++i)
		{
			iEditorVarInput* pIn = mvRows[i].mpVarInput;
			if(pIn && pIn->GetVar() && pIn->GetVar()->GetVarType())
			{
				pIn->GetVar()->SetValue(pIn->GetVar()->GetVarType()->GetDefaultValue());
				pIn->Update();
			}
		}
	}

private:
	std::vector<sVarCardRow> mvRows;
	float mfContentWidth;
};

//-------------------------------------------------------------------
// cModelEditorWindowUserSettings
//-------------------------------------------------------------------

cModelEditorWindowUserSettings::cModelEditorWindowUserSettings(cModelEditor* apEditor)
	: iEditorWindowPopUp(apEditor, "User Settings Window", true, true, false, cVector2f(860, 620))
{
	mpEditor = apEditor;
	mpInputPanel = NULL;
	mpHeaderCard = NULL;
	mpHeaderAccent = NULL;
	mpLabelType = NULL;
	mpComboBoxType = NULL;
	mpLabelSubType = NULL;
	mpComboBoxSubType = NULL;
	mpLabelStats = NULL;
	mpLabelClassDesc = NULL;
	mpLabelFilter = NULL;
	mpTextFilter = NULL;
	mpBtnClearFilter = NULL;
	mpBtnModifiedOnly = NULL;
	mpBtnResetDefaults = NULL;
	mpFrameVars = NULL;
	mpLabelEmptyState = NULL;
	mpFooterDivider = NULL;
	mpLabelFooterHint = NULL;
	mpBtnDone = NULL;
	mbModifiedOnly = false;
}

//-------------------------------------------------------------------

cModelEditorWindowUserSettings::~cModelEditorWindowUserSettings()
{
	if(mpInputPanel)
	{
		hplDelete(mpInputPanel);
		mpInputPanel = NULL;
	}
}

//-------------------------------------------------------------------

void cModelEditorWindowUserSettings::OnSetActive(bool abX)
{
	iEditorWindowPopUp::OnSetActive(abX);

	if(!abX)
	{
		// Always tear down mpInputPanel on close so Reset()/Load() can never leave dangling cEditorClassInstance*
		if(mpInputPanel)
		{
			hplDelete(mpInputPanel);
			mpInputPanel = NULL;
		}
		return;
	}

	if(mpInputPanel)
	{
		hplDelete(mpInputPanel);
		mpInputPanel = NULL;
	}

	ApplyThemeColors();

	mbModifiedOnly = false;
	if(mpBtnModifiedOnly) mpBtnModifiedOnly->SetPressed(false, false);
	if(mpTextFilter) mpTextFilter->SetText(_W(""));

	cModelEditorWorld* pEntity = (cModelEditorWorld*)mpEditor->GetEditorWorld();
	cEditorClassInstance* pClass = pEntity ? pEntity->GetClass() : NULL;
	if(pClass && pClass->GetClass())
	{
		cEditorUserClassSubType* pSubType = (cEditorUserClassSubType*)pClass->GetClass();
		cEditorUserClassType* pParentType = pSubType->GetParent();
		if(pParentType)
		{
			mpComboBoxType->SetSelectedItem(pParentType->GetIndex(), false, false);
			mpComboBoxSubType->ClearItems();
			for(int i = 0; i < pParentType->GetSubTypeNum(); ++i)
				mpComboBoxSubType->AddItem(pParentType->GetSubType(i)->GetName());
			bool bEnabled = (mpComboBoxSubType->GetItemNum() > 1);
			mpComboBoxSubType->SetSelectedItem(pSubType->GetIndex(), false, false);
			mpLabelSubType->SetEnabled(bEnabled);
			mpComboBoxSubType->SetEnabled(bEnabled);
		}
		PopulateVarList();
		ApplyThemeColors();
	}
	else
	{
		mpComboBoxType->SetSelectedItem(0);
		mpEditor->ShowMessageBox(_W("Warning"), _W("Model has no type, falling back to defaults"), _W("OK"), _W(""), NULL, NULL);
	}
}

//-------------------------------------------------------------------

void cModelEditorWindowUserSettings::OnInitLayout()
{
	iEditorWindowPopUp::OnInitLayout();
	mpWindow->SetText(_W("User Defined Variables - Entity Behavior & Properties"));

	const float fWinW = mpWindow->GetSize().x;
	const float fWinH = mpWindow->GetSize().y;
	const float fPad = 14.0f;
	const float fInnerW = fWinW - fPad * 2.0f;

	// =========================================================================
	// 1. Top Entity Class Banner Card
	// =========================================================================
	float fY = 30.0f;
	mpHeaderCard = mpSet->CreateWidgetFrame(cVector3f(fPad, fY, 0.1f), cVector2f(fInnerW, 82.0f), true, mpWindow);
	mpHeaderCard->SetDrawBackground(true);

	mpHeaderAccent = mpSet->CreateWidgetFrame(cVector3f(0.0f, 0.0f, 0.2f), cVector2f(4.0f, 82.0f), false, mpHeaderCard);
	mpHeaderAccent->SetDrawBackground(true);

	mpLabelType = mpSet->CreateWidgetLabel(cVector3f(14.0f, 13.0f, 0.2f), cVector2f(78.0f, 18.0f), _W("Entity Type"), mpHeaderCard);
	mpLabelType->SetDefaultFontSize(cVector2f(12.0f));

	mpComboBoxType = mpSet->CreateWidgetComboBox(cVector3f(96.0f, 10.0f, 0.2f), cVector2f(185.0f, 24.0f), _W(""), mpHeaderCard);
	mpComboBoxType->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(TypeList_OnChange));

	mpLabelSubType = mpSet->CreateWidgetLabel(cVector3f(296.0f, 13.0f, 0.2f), cVector2f(62.0f, 18.0f), _W("SubType"), mpHeaderCard);
	mpLabelSubType->SetDefaultFontSize(cVector2f(12.0f));

	mpComboBoxSubType = mpSet->CreateWidgetComboBox(cVector3f(362.0f, 10.0f, 0.2f), cVector2f(195.0f, 24.0f), _W(""), mpHeaderCard);
	mpComboBoxSubType->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(SubTypeList_OnChange));

	mpLabelStats = mpSet->CreateWidgetLabel(cVector3f(568.0f, 13.0f, 0.2f), cVector2f(fInnerW - 582.0f, 18.0f), _W(""), mpHeaderCard);
	mpLabelStats->SetDefaultFontSize(cVector2f(11.5f));
	mpLabelStats->SetTextAlign(eFontAlign_Right);

	mpLabelClassDesc = mpSet->CreateWidgetLabel(cVector3f(14.0f, 43.0f, 0.2f), cVector2f(fInnerW - 28.0f, 34.0f), _W(""), mpHeaderCard);
	mpLabelClassDesc->SetDefaultFontSize(cVector2f(11.0f));
	mpLabelClassDesc->SetWordWrap(true);

	fY += 90.0f;

	// =========================================================================
	// 2. Search / Filter & Quick Actions Toolbar
	// =========================================================================
	mpLabelFilter = mpSet->CreateWidgetLabel(cVector3f(fPad, fY + 4.0f, 0.1f), cVector2f(48.0f, 18.0f), _W("Search:"), mpWindow);
	mpLabelFilter->SetDefaultFontSize(cVector2f(12.0f));

	mpTextFilter = mpSet->CreateWidgetTextBox(cVector3f(fPad + 52.0f, fY, 0.1f), cVector2f(290.0f, 25.0f), _W(""), mpWindow);
	mpTextFilter->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(Filter_OnChange));
	mpTextFilter->SetToolTip(_W("Filter variables by name, type, or description"));
	mpTextFilter->SetToolTipEnabled(true);

	mpBtnClearFilter = mpSet->CreateWidgetButton(cVector3f(fPad + 348.0f, fY, 0.1f), cVector2f(56.0f, 25.0f), _W("Clear"), mpWindow);
	mpBtnClearFilter->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	mpBtnModifiedOnly = mpSet->CreateWidgetButton(cVector3f(fPad + 414.0f, fY, 0.1f), cVector2f(126.0f, 25.0f), _W("Modified Only"), mpWindow, true);
	mpBtnModifiedOnly->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));
	mpBtnModifiedOnly->SetToolTip(_W("Show only variables whose value differs from EntityTypes.cfg defaults"));
	mpBtnModifiedOnly->SetToolTipEnabled(true);

	mpBtnResetDefaults = mpSet->CreateWidgetButton(cVector3f(fWinW - fPad - 134.0f, fY, 0.1f), cVector2f(134.0f, 25.0f), _W("Reset Defaults"), mpWindow);
	mpBtnResetDefaults->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));
	mpBtnResetDefaults->SetToolTip(_W("Reset all variables for this entity class back to their default values"));
	mpBtnResetDefaults->SetToolTipEnabled(true);

	fY += 33.0f;

	// =========================================================================
	// 3. Scrollable Variable Cards Well
	// =========================================================================
	const float fFooterH = 44.0f;
	const float fVarsH = fWinH - fY - fFooterH - 8.0f;

	mpFrameVars = mpSet->CreateWidgetFrame(cVector3f(fPad, fY, 0.1f), cVector2f(fInnerW, fVarsH), true, mpWindow, true, true);
	mpFrameVars->SetDrawBackground(true);

	mpLabelEmptyState = mpSet->CreateWidgetLabel(cVector3f(24.0f, 28.0f, 0.3f), cVector2f(fInnerW - 60.0f, 24.0f), _W("No variables match the current filter."), mpFrameVars);
	mpLabelEmptyState->SetDefaultFontSize(cVector2f(12.0f));
	mpLabelEmptyState->SetVisible(false);

	// =========================================================================
	// 4. Footer Legend & Done Button
	// =========================================================================
	float fFooterY = fWinH - fFooterH;
	mpFooterDivider = mpSet->CreateWidgetFrame(cVector3f(fPad, fFooterY, 0.1f), cVector2f(fInnerW, 1.0f), false, mpWindow);
	mpFooterDivider->SetDrawBackground(true);

	mpLabelFooterHint = mpSet->CreateWidgetLabel(cVector3f(fPad, fFooterY + 12.0f, 0.1f), cVector2f(fInnerW - 130.0f, 20.0f),
		_W("Highlighted left bar = modified from default  |  Changes apply live to this model"), mpWindow);
	mpLabelFooterHint->SetDefaultFontSize(cVector2f(11.0f));

	mpBtnDone = mpSet->CreateWidgetButton(cVector3f(fWinW - fPad - 110.0f, fFooterY + 8.0f, 0.1f), cVector2f(110.0f, 28.0f), _W("Done"), mpWindow);
	mpBtnDone->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	ApplyThemeColors();
	PopulateTypeList();
}

//-------------------------------------------------------------------

void cModelEditorWindowUserSettings::ApplyThemeColors()
{
	bool bModern = (mpSet && mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme());
	if(!bModern) return;

	const cGuiSkinThemeColors& tc = mpSet->GetSkin()->GetThemeColors();

	if(mpHeaderCard)      mpHeaderCard->SetBackGroundColor(tc.mCardSurface);
	if(mpHeaderAccent)    mpHeaderAccent->SetBackGroundColor(tc.mAccent);
	if(mpLabelType)       mpLabelType->SetDefaultFontColor(tc.mTextTitle);
	if(mpLabelSubType)    mpLabelSubType->SetDefaultFontColor(tc.mTextTitle);
	if(mpLabelStats)      mpLabelStats->SetDefaultFontColor(tc.mAccentBright);
	if(mpLabelClassDesc)  mpLabelClassDesc->SetDefaultFontColor(tc.mTextPrimary);
	if(mpLabelFilter)     mpLabelFilter->SetDefaultFontColor(tc.mTextTitle);
	if(mpFrameVars)       mpFrameVars->SetBackGroundColor(tc.mInputWell);
	if(mpLabelEmptyState) mpLabelEmptyState->SetDefaultFontColor(tc.mTextMuted);
	if(mpFooterDivider)   mpFooterDivider->SetBackGroundColor(tc.mBorderStrong);
	if(mpLabelFooterHint) mpLabelFooterHint->SetDefaultFontColor(tc.mTextMuted);

	if(mpInputPanel)
		mpInputPanel->RefreshThemeAndBadges(mpSet->GetSkin());
}

//-------------------------------------------------------------------

void cModelEditorWindowUserSettings::OnUpdate(float afTimeStep)
{
}

//-------------------------------------------------------------------

bool cModelEditorWindowUserSettings::TypeList_OnChange(iWidget* apWidget, const cGuiMessageData& aData)
{
	PopulateSubTypeList();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cModelEditorWindowUserSettings, TypeList_OnChange);

//-------------------------------------------------------------------

bool cModelEditorWindowUserSettings::SubTypeList_OnChange(iWidget* apWidget, const cGuiMessageData& aData)
{
	int lTypeIdx = mpComboBoxType->GetSelectedItem();
	int lSubTypeIdx = mpComboBoxSubType->GetSelectedItem();

	cEditorUserClassDefinition* pDef = mpEditor->GetClassDefinitionManager()->GetDefinition(eUserClassDefinition_Entity);
	if(pDef == NULL || lTypeIdx < 0 || lTypeIdx >= pDef->GetTypeNum())
		return true;

	cEditorUserClassType* pType = pDef->GetType(lTypeIdx);
	if(pType == NULL || lSubTypeIdx < 0 || lSubTypeIdx >= pType->GetSubTypeNum())
		return true;

	cEditorUserClassSubType* pClass = pType->GetSubType(lSubTypeIdx);
	if(pClass == NULL)
		return true;

	cModelEditorWorld* pEntity = (cModelEditorWorld*)mpEditor->GetEditorWorld();
	pEntity->SetType(pClass);
	pEntity->IncModifications();

	PopulateVarList();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cModelEditorWindowUserSettings, SubTypeList_OnChange);

//-------------------------------------------------------------------

bool cModelEditorWindowUserSettings::Filter_OnChange(iWidget* apWidget, const cGuiMessageData& aData)
{
	ApplyFilter();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cModelEditorWindowUserSettings, Filter_OnChange);

//-------------------------------------------------------------------

bool cModelEditorWindowUserSettings::Button_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == mpBtnClearFilter)
	{
		if(mpTextFilter) mpTextFilter->SetText(_W(""));
		mbModifiedOnly = false;
		if(mpBtnModifiedOnly) mpBtnModifiedOnly->SetPressed(false, false);
		ApplyFilter();
	}
	else if(apWidget == mpBtnModifiedOnly)
	{
		mbModifiedOnly = mpBtnModifiedOnly->IsPressed();
		ApplyFilter();
	}
	else if(apWidget == mpBtnResetDefaults)
	{
		if(mpInputPanel)
		{
			mpInputPanel->ResetAllToDefaults();
			if(mpEditor && mpEditor->GetEditorWorld())
				mpEditor->GetEditorWorld()->IncModifications();
			ApplyFilter();
			UpdateClassSummary();
		}
	}
	else if(apWidget == mpBtnDone)
	{
		SetActive(false);
	}

	return true;
}
kGuiCallbackDeclaredFuncEnd(cModelEditorWindowUserSettings, Button_OnPressed);

//-------------------------------------------------------------------

bool cModelEditorWindowUserSettings::VarValue_OnChanged(void* apObj, iEditorVarInput* apInput)
{
	cModelEditorWindowUserSettings* pSelf = (cModelEditorWindowUserSettings*)apObj;
	if(apInput)
		apInput->CopyValueToVar();

	if(pSelf)
	{
		if(pSelf->mpEditor && pSelf->mpEditor->GetEditorWorld())
			pSelf->mpEditor->GetEditorWorld()->IncModifications();
		if(pSelf->mpInputPanel)
			pSelf->mpInputPanel->RefreshThemeAndBadges(pSelf->mpSet ? pSelf->mpSet->GetSkin() : NULL);
		pSelf->UpdateClassSummary();
	}
	return true;
}

//-------------------------------------------------------------------

void cModelEditorWindowUserSettings::PopulateTypeList()
{
	cEditorUserClassDefinition* pDef = mpEditor->GetClassDefinitionManager()->GetDefinition(eUserClassDefinition_Entity);
	mpComboBoxType->ClearItems();

	for(int i = 0; i < pDef->GetTypeNum(); ++i)
	{
		cEditorUserClassType* pType = pDef->GetType(i);
		mpComboBoxType->AddItem(pType->GetName());
	}
}

//-------------------------------------------------------------------

void cModelEditorWindowUserSettings::PopulateSubTypeList()
{
	mpLabelSubType->SetEnabled(true);
	mpComboBoxSubType->SetEnabled(true);
	mpComboBoxSubType->ClearItems();

	cEditorUserClassDefinition* pDef = mpEditor->GetClassDefinitionManager()->GetDefinition(eUserClassDefinition_Entity);
	int lTypeIdx = mpComboBoxType->GetSelectedItem();
	if(pDef == NULL || lTypeIdx < 0 || lTypeIdx >= pDef->GetTypeNum())
		return;

	cEditorUserClassType* pType = pDef->GetType(lTypeIdx);
	for(int i = 0; i < pType->GetSubTypeNum(); ++i)
	{
		cEditorUserClassSubType* pSubType = pType->GetSubType(i);
		mpComboBoxSubType->AddItem(pSubType->GetName());
	}
	bool bEnabled = (mpComboBoxSubType->GetItemNum() > 1);

	mpComboBoxSubType->SetSelectedItem(pType->GetDefaultSubTypeIndex());
	mpLabelSubType->SetEnabled(bEnabled);
	mpComboBoxSubType->SetEnabled(bEnabled);
}

//-------------------------------------------------------------------

void cModelEditorWindowUserSettings::PopulateVarList()
{
	cModelEditorWorld* pEntity = (cModelEditorWorld*)mpEditor->GetEditorWorld();
	cEditorClassInstance* pClass = pEntity->GetClass();

	if(mpInputPanel)
	{
		hplDelete(mpInputPanel);
		mpInputPanel = NULL;
	}

	if(pClass)
	{
		mpInputPanel = hplNew(cModelEditorVarCardPanel, (pClass));
		mpInputPanel->SetCallback(this, VarValue_OnChanged);
		mpInputPanel->Create(this, mpFrameVars);
		mpInputPanel->Update();
	}

	ApplyFilter();
	UpdateClassSummary();
}

//-------------------------------------------------------------------

void cModelEditorWindowUserSettings::ApplyFilter()
{
	tString sFilter = mpTextFilter ? ToLowerAscii(cString::To8Char(mpTextFilter->GetText())) : "";
	int lVisible = 0;
	if(mpInputPanel)
	{
		lVisible = mpInputPanel->ReflowRows(sFilter, mbModifiedOnly);
		mpInputPanel->RefreshThemeAndBadges(mpSet ? mpSet->GetSkin() : NULL);
	}

	if(mpLabelEmptyState)
	{
		bool bEmpty = (lVisible == 0);
		mpLabelEmptyState->SetVisible(bEmpty);
		if(bEmpty)
		{
			if(mbModifiedOnly && sFilter.empty())
				mpLabelEmptyState->SetText(_W("No modified variables - all settings are currently at their defaults."));
			else
				mpLabelEmptyState->SetText(_W("No variables match the current search filter."));
		}
	}

	UpdateClassSummary();
}

//-------------------------------------------------------------------

void cModelEditorWindowUserSettings::UpdateClassSummary()
{
	tString sType = mpComboBoxType ? cString::To8Char(mpComboBoxType->GetText()) : "";
	tString sSubType = mpComboBoxSubType ? cString::To8Char(mpComboBoxSubType->GetText()) : "";

	if(mpLabelClassDesc)
		mpLabelClassDesc->SetText(LookupEntityClassGuide(sType, sSubType));

	if(mpLabelStats)
	{
		int lTotal = mpInputPanel ? mpInputPanel->GetTotalCount() : 0;
		int lMod = mpInputPanel ? mpInputPanel->GetModifiedCount() : 0;
		tWString sStats = cString::ToStringW(lTotal) + _W(" properties");
		if(lMod > 0)
			sStats += _W("  |  ") + cString::ToStringW(lMod) + _W(" modified");
		else
			sStats += _W("  |  All default");
		mpLabelStats->SetText(sStats);
	}
}

//-------------------------------------------------------------------
